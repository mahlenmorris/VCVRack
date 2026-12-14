// Blinkenlights is a visual module solely devoted to filling a patch with
// pleasing visual fluff. Inspired by the lighting props on film sets. The name
// is from cards posted in labs such as described here:
// https://en.wikipedia.org/wiki/Blinkenlights

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

#include "plugin.hpp"

// #define MEASURE_FRAME_TIME 1
#ifdef MEASURE_FRAME_TIME
#include <chrono>
#endif

struct NamedColor {
  const char* id;
  const char* label;
  NVGcolor color;
};

static const int LIGHT_COLORS_COUNT = 9;
// These triples are:
// * the name we store internally and use in json
// * the name that appears in the menu
// * the color itself as far as the Rack UI code is concerned (NVGcolor)
static const NamedColor LIGHT_COLORS[LIGHT_COLORS_COUNT] = {
    {"red", "Red", SCHEME_RED},
    {"orange", "Orange", SCHEME_ORANGE},
    {"yellow", "Yellow", SCHEME_YELLOW},
    {"green", "Green", SCHEME_GREEN},
    {"cyan", "Cyan", SCHEME_CYAN},
    {"blue", "Blue", SCHEME_BLUE},
    {"purple", "Purple", SCHEME_PURPLE},
    {"white", "White", SCHEME_WHITE},
    {"light_gray", "Light Gray", SCHEME_LIGHT_GRAY},
};

struct NamedLightChanges {
  // Name we save.
  const char* id;
  // Name we show.
  const char* name;
  // Envelope rates (1 / seconds): Large numbers transition states faster than
  // smaller numbers.
  float attack_lambda;
  float decay_lambda;
};

static const int LIGHT_CHANGES_COUNT = 4;
static const NamedLightChanges LIGHT_CHANGES[LIGHT_CHANGES_COUNT] = {
    {"digital", "Digital", 1000.f, 1000.f},
    {"incandescent", "Incandescent", 80.f, 12.f},
    {"slow_fade", "Slow Fade", 80.f, 3.f},
    {"watery", "Watery", 1.f, 1.f},
};

// Message passed left-to-right between adjacent Blinkenlights via Rack's
// expander protocol to propagate menu settings down a row of modules.
struct BlinkenlightsMessage {
  // Monotonically increasing sequence ID; 0 means no message yet.
  uint64_t seq = 0;
  int color_index = 0;
  int light_change_index = 0;
  int rows = 4;
  bool invert = false;
};

static std::atomic<uint64_t> next_blinkenlights_message_seq{1};

struct LightCell {
  // Logical on/off state (0..1) set by LightPattern. Since it takes time to get
  // to full bright/dark, we need to remember what we're headed to.
  float target = 0.f;
  // Current smoothed optical brightness (0..1) rendered by the display.
  float brightness = 0.f;
  NVGcolor color = SCHEME_GREEN;
};

struct LightGrid {
  // Envelope rates (1 / seconds) for brightening and dimming.
  float attack_lambda = 80.f;
  float decay_lambda = 12.f;

  int cols = 0;
  int rows = 0;
  std::vector<LightCell> cells;

  void resize(int new_cols, int new_rows) {
    cols = std::max(0, new_cols);
    rows = std::max(0, new_rows);
    cells.assign(cols * rows, LightCell{});
  }

  // This maps the 2D grid onto the 1D array by starting at the upper left and
  // working across the columns left to right and then top to bottom
  LightCell& at(int col, int row) { return cells[row * cols + col]; }

  const LightCell& at(int col, int row) const {
    return cells[row * cols + col];
  }

  // Turns all the lights off (sets logical target to 0).
  void clear() {
    for (LightCell& cell : cells) {
      cell.target = 0.f;
    }
  }

  void setColor(NVGcolor color) {
    for (LightCell& cell : cells) {
      cell.color = color;
    }
  }

  void setLightChanges(float attack, float decay) {
    attack_lambda = attack;
    decay_lambda = decay;
  }

  // Immediately sets displayed brightness to match logical target (with
  // invert).
  void snapBrightness(bool invert) {
    for (LightCell& cell : cells) {
      float desired = invert ? (1.f - cell.target) : cell.target;
      cell.brightness = clamp(desired, 0.f, 1.f);
    }
  }

  // Advances optical brightness toward target with fast attack / slower decay.
  void updateBrightness(float dt, bool invert) {
    if (dt <= 0.f) {
      return;
    }
    for (LightCell& cell : cells) {
      float desired =
          clamp(invert ? (1.f - cell.target) : cell.target, 0.f, 1.f);
      if (cell.brightness == desired) {
        continue;
      }
      float lambda = (desired > cell.brightness) ? attack_lambda : decay_lambda;
      float alpha = 1.f - std::exp(-lambda * dt);
      cell.brightness += (desired - cell.brightness) * alpha;
      if (std::fabs(desired - cell.brightness) < 1e-3f) {
        cell.brightness = desired;
      }
    }
  }
};

struct LightPattern {
  virtual ~LightPattern() = default;
  // Initialize the pattern to follow.
  virtual void configure(int cols, int rows) = 0;
  // Update the pattern for the next frame. Probably does nothing if next_frame
  // is false.
  virtual void step(bool next_frame, LightGrid& grid) = 0;
  // So that patterns can be saved and restored and passed along when a module
  // is copied.
  virtual json_t* dataToJson() const { return nullptr; }
  virtual void dataFromJson(json_t* rootJ, int cols, int rows) {}
};

struct SequentialBlockPattern : LightPattern {
  static constexpr int MAX_ROWS = 20;
  enum SequenceType {
    UP,
    DOWN,
    UP_DOWN,
    MIDDLE_OUT,
    ENDS_IN,
    SEQUENCE_TYPES_COUNT
  };
  SequenceType seq_type = UP;
  int block_count = 0;
  int previous_cycle = -1;
  int current_cycle = 0;
  bool initialized = false;

  // How many steps there are in one complete cycle of lights.
  int cycleLength() const {
    if (block_count <= 0) {
      return 0;
    }
    switch (seq_type) {
      case UP:
      case DOWN:
        return block_count;
      case UP_DOWN:
        return (block_count <= 2) ? block_count : (2 * block_count - 2);
      case MIDDLE_OUT:
      case ENDS_IN:
        return (block_count <= 2) ? block_count : ((block_count + 1) / 2);
      default:
        return block_count;
    }
  }

  void setBlock(LightGrid& grid, int block, float brightness) const {
    if (block_count <= 0 || block < 0 || block >= block_count) {
      return;
    }
    int row_start = (block * grid.rows) / block_count;
    int row_end = ((block + 1) * grid.rows) / block_count;
    for (int col = 0; col < grid.cols; ++col) {
      for (int row = row_start; row < row_end; ++row) {
        grid.at(col, row).target = brightness;
      }
    }
  }

  // Sets the brightness of all lights in 'grid' that are lit in step 'cycle' to
  // 'brightness'.
  void setCycle(LightGrid& grid, int cycle, float brightness) const {
    switch (seq_type) {
      case UP: {
        setBlock(grid, block_count - 1 - cycle, brightness);
        break;
      }
      case DOWN: {
        setBlock(grid, cycle, brightness);
        break;
      }
      case UP_DOWN: {
        int block = (cycle < block_count) ? (block_count - 1 - cycle)
                                          : (cycle - (block_count - 1));
        setBlock(grid, block, brightness);
        break;
      }
      case MIDDLE_OUT: {
        if (block_count <= 2) {
          setBlock(grid, cycle, brightness);
        } else {
          int left = (block_count - 1) / 2 - cycle;
          int right = block_count / 2 + cycle;
          setBlock(grid, left, brightness);
          if (right != left) {
            setBlock(grid, right, brightness);
          }
        }
        break;
      }
      case ENDS_IN: {
        if (block_count <= 2) {
          setBlock(grid, cycle, brightness);
        } else {
          int left = cycle;
          int right = block_count - 1 - cycle;
          setBlock(grid, left, brightness);
          if (right != left) {
            setBlock(grid, right, brightness);
          }
        }
        break;
      }
      default:
        break;
    }
  }

  void configure(int cols, int rows) override {
    block_count = std::min(MAX_ROWS, rows);
    previous_cycle = -1;
    current_cycle = 0;
    initialized = false;

    if (cols <= 0 || rows <= 0) {
      block_count = 0;
      return;
    }

    // Pick a SequenceType at random.
    int type_idx =
        clamp((int)std::floor(random::uniform() *
                              (int)SequenceType::SEQUENCE_TYPES_COUNT),
              0, (int)SequenceType::SEQUENCE_TYPES_COUNT - 1);
    seq_type = (SequenceType)type_idx;

    // Pick a random place in the sequence to start at.
    int len = cycleLength();
    if (len > 0) {
      current_cycle =
          clamp((int)std::floor(random::uniform() * len), 0, len - 1);
    }
  }

  void step(bool next_frame, LightGrid& grid) override {
    int len = cycleLength();
    if (len <= 0) {
      return;
    }

    if (!initialized) {
      grid.clear();
      setCycle(grid, current_cycle, 1.f);
      initialized = true;
      return;
    }

    if (next_frame) {
      previous_cycle = current_cycle;
      current_cycle = (current_cycle + 1) % len;

      // Turn off all the previously lit cells.
      setCycle(grid, previous_cycle, 0.f);
      // Turn on all the new cells.
      setCycle(grid, current_cycle, 1.f);
    }
  }

  json_t* dataToJson() const override {
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "seq_type", json_integer((int)seq_type));
    json_object_set_new(rootJ, "current_cycle", json_integer(current_cycle));
    return rootJ;
  }

  void dataFromJson(json_t* rootJ, int cols, int rows) override {
    if (!rootJ || cols <= 0 || rows <= 0) {
      return;
    }
    block_count = std::min(MAX_ROWS, rows);

    json_t* typeJ = json_object_get(rootJ, "seq_type");
    if (json_is_integer(typeJ)) {
      int type_idx = (int)json_integer_value(typeJ);
      if (type_idx >= 0 && type_idx < (int)SequenceType::SEQUENCE_TYPES_COUNT) {
        seq_type = (SequenceType)type_idx;
      }
    }

    int len = cycleLength();
    current_cycle = 0;
    json_t* cycleJ = json_object_get(rootJ, "current_cycle");
    if (json_is_integer(cycleJ) && len > 0) {
      int loaded_cycle = (int)json_integer_value(cycleJ);
      if (loaded_cycle >= 0 && loaded_cycle < len) {
        current_cycle = loaded_cycle;
      }
    }

    previous_cycle = -1;
    initialized = false;
  }
};

struct RandomBlockPattern : LightPattern {
  static constexpr int MAX_ROWS = 20;
  // Shuffled list of segment numbers [0 .. rows-1].
  std::vector<int> blocks;
  int previous_cycle = -1;
  int current_cycle = 0;
  bool initialized = false;

  void setBlock(LightGrid& grid, int block, float brightness) const {
    int count = (int)blocks.size();
    int row_start = (block * grid.rows) / count;
    int row_end = ((block + 1) * grid.rows) / count;
    for (int col = 0; col < grid.cols; ++col) {
      for (int row = row_start; row < row_end; ++row) {
        grid.at(col, row).target = brightness;
      }
    }
  }

  void configure(int cols, int rows) override {
    blocks.clear();
    previous_cycle = -1;
    current_cycle = 0;
    initialized = false;

    if (cols <= 0 || rows <= 0) {
      return;
    }

    // Initialize blocks to 0..cycle_count-1.
    int row_count = std::min(MAX_ROWS, rows);
    blocks.resize(row_count);
    for (int i = 0; i < row_count; ++i) {
      blocks[i] = i;
    }

    // Shuffle the blocks.
    std::random_device rd;
    std::mt19937 random_source(rd());
    std::shuffle(blocks.begin(), blocks.end(), random_source);
  }

  void step(bool next_frame, LightGrid& grid) override {
    if (blocks.empty()) {
      return;
    }

    if (!initialized) {
      grid.clear();
      setBlock(grid, blocks[current_cycle], 1.f);
      initialized = true;
      return;
    }

    if (next_frame) {
      previous_cycle = current_cycle;
      current_cycle = (current_cycle + 1) % (int)blocks.size();

      // Turn off all the previously lit cells.
      setBlock(grid, blocks[previous_cycle], 0.f);
      // Turn on all the new cells.
      setBlock(grid, blocks[current_cycle], 1.f);
    }
  }

  json_t* dataToJson() const override {
    json_t* rootJ = json_object();
    json_t* blocksJ = json_array();
    for (int block : blocks) {
      json_array_append_new(blocksJ, json_integer(block));
    }
    json_object_set_new(rootJ, "blocks", blocksJ);
    return rootJ;
  }

  void dataFromJson(json_t* rootJ, int cols, int rows) override {
    if (!rootJ || cols <= 0 || rows <= 0) {
      return;
    }
    json_t* blocksJ = json_object_get(rootJ, "blocks");
    if (!json_is_array(blocksJ)) {
      return;
    }

    int expected_count = std::min(MAX_ROWS, rows);
    if ((int)json_array_size(blocksJ) != expected_count) {
      return;
    }

    std::vector<int> loaded;
    loaded.reserve(expected_count);
    for (int i = 0; i < expected_count; ++i) {
      json_t* elemJ = json_array_get(blocksJ, i);
      if (!json_is_integer(elemJ)) {
        return;
      }
      int block = (int)json_integer_value(elemJ);
      if (block < 0 || block >= expected_count) {
        return;
      }
      loaded.push_back(block);
    }

    blocks = std::move(loaded);
    previous_cycle = -1;
    current_cycle = 0;
    initialized = false;
  }
};

struct Blinkenlights : Module {
  static constexpr int DEFAULT_WIDTH = 6;  // HP
  static constexpr int DEFAULT_COLS = 1;
  static constexpr int DEFAULT_ROWS = 4;
  static constexpr int MIN_ROWS = 2;
  static constexpr int MAX_ROWS = 20;

  enum ParamId { PARAMS_LEN };
  enum InputId { INPUTS_LEN };
  enum OutputId { OUTPUTS_LEN };
  enum LightId { LIGHTS_LEN };

  LightGrid grid;
  RandomBlockPattern random_block_pattern;
  SequentialBlockPattern sequential_block_pattern;

  int format = 0;
  std::string color_id = "green";
  std::string light_change_id = "incandescent";
  bool invert = false;
  // Cable whose input we are watching, or -1 if not found a good cable yet.
  int64_t watched_cable_id = -1;
  // If set, need to select a cable to read from.
  bool pick_cable = true;

  // Double-buffered expander messages received from the Blinkenlights to our
  // left, plus handoff state between the UI and audio threads.
  BlinkenlightsMessage left_messages[2];
  uint64_t last_received_seq = 0;
  BlinkenlightsMessage outgoing_message;
  std::atomic<bool> send_to_right_requested{false};
  BlinkenlightsMessage incoming_message;
  std::atomic<bool> has_incoming_message{false};

  Blinkenlights() {
    config(PARAMS_LEN, INPUTS_LEN, OUTPUTS_LEN, LIGHTS_LEN);
    leftExpander.producerMessage = &left_messages[0];
    leftExpander.consumerMessage = &left_messages[1];
    invert = (random::uniform() >= 0.5f);
    grid.resize(DEFAULT_COLS, DEFAULT_ROWS);
    grid.setColor(getLightColor());
    setLightChange(light_change_id);
    pickRandomFormat();
    reset_patterns();
  }

  ~Blinkenlights() {}

  LightPattern& activePattern() {
    switch (format) {
      case 1:
        return sequential_block_pattern;
      case 0:
      default:
        return random_block_pattern;
    }
  }

  void pickRandomFormat() {
    // 66.6% chance of format 0 (RandomBlockPattern), 33.3% chance of format 1
    // (SequentialBlockPattern).
    format = (random::uniform() < (2.f / 3.f)) ? 0 : 1;
  }

  void reset_patterns() {
    random_block_pattern.configure(grid.cols, grid.rows);
    sequential_block_pattern.configure(grid.cols, grid.rows);
    activePattern().step(false, grid);
    grid.snapBrightness(invert);
  }

  void randomizePattern() {
    pickRandomFormat();
    reset_patterns();
  }

  NVGcolor getLightColor() const {
    for (const NamedColor& entry : LIGHT_COLORS) {
      if (color_id == entry.id) {
        return entry.color;
      }
    }
    return SCHEME_GREEN;
  }

  void setLightColor(const std::string& id) {
    for (const NamedColor& entry : LIGHT_COLORS) {
      if (id == entry.id) {
        color_id = id;
        grid.setColor(entry.color);
        return;
      }
    }
  }

  void setLightChange(const std::string& id) {
    for (const NamedLightChanges& entry : LIGHT_CHANGES) {
      if (id == entry.id) {
        light_change_id = id;
        grid.setLightChanges(entry.attack_lambda, entry.decay_lambda);
        return;
      }
    }
  }

  void setRows(int new_rows) {
    new_rows = clamp(new_rows, MIN_ROWS, MAX_ROWS);
    if (new_rows == grid.rows) {
      // No change? Nothing else to do.
      return;
    }
    // Change -> reset the pattern and the current cycle.
    grid.resize(grid.cols, new_rows);
    grid.setColor(getLightColor());
    reset_patterns();
  }

  // Save and retrieve menu choice(s) and pattern state.
  json_t* dataToJson() override {
    json_t* rootJ = json_object();
    json_object_set_new(rootJ, "color", json_string(color_id.c_str()));
    json_object_set_new(rootJ, "light_change",
                        json_string(light_change_id.c_str()));
    json_object_set_new(rootJ, "rows", json_integer(grid.rows));
    json_object_set_new(rootJ, "invert", json_boolean(invert));
    json_object_set_new(rootJ, "format", json_integer(format));
    if (watched_cable_id >= 0) {
      json_object_set_new(rootJ, "watched_cable_id",
                          json_integer(watched_cable_id));
    }
    json_t* randomPatternJ = random_block_pattern.dataToJson();
    if (randomPatternJ) {
      json_object_set_new(rootJ, "random_block_pattern", randomPatternJ);
    }
    json_t* seqPatternJ = sequential_block_pattern.dataToJson();
    if (seqPatternJ) {
      json_object_set_new(rootJ, "sequential_block_pattern", seqPatternJ);
    }
    return rootJ;
  }

  void dataFromJson(json_t* rootJ) override {
    if (!rootJ) {
      return;
    }
    json_t* colorJ = json_object_get(rootJ, "color");
    if (json_is_string(colorJ)) {
      setLightColor(json_string_value(colorJ));
    }
    json_t* lightChangeJ = json_object_get(rootJ, "light_change");
    if (json_is_string(lightChangeJ)) {
      setLightChange(json_string_value(lightChangeJ));
    }
    json_t* rowsJ = json_object_get(rootJ, "rows");
    if (json_is_integer(rowsJ)) {
      setRows((int)json_integer_value(rowsJ));
    }
    json_t* invertJ = json_object_get(rootJ, "invert");
    if (json_is_boolean(invertJ)) {
      invert = json_boolean_value(invertJ);
    }
    json_t* formatJ = json_object_get(rootJ, "format");
    if (json_is_integer(formatJ)) {
      int loaded_format = (int)json_integer_value(formatJ);
      if (loaded_format == 0 || loaded_format == 1) {
        format = loaded_format;
      }
    }
    json_t* cableJ = json_object_get(rootJ, "watched_cable_id");
    if (json_is_integer(cableJ)) {
      int64_t id = json_integer_value(cableJ);
      if (id >= 0) {
        watched_cable_id = id;
        pick_cable = false;
      }
    }
    json_t* randomPatternJ = json_object_get(rootJ, "random_block_pattern");
    if (randomPatternJ) {
      random_block_pattern.dataFromJson(randomPatternJ, grid.cols, grid.rows);
    }
    json_t* seqPatternJ = json_object_get(rootJ, "sequential_block_pattern");
    if (seqPatternJ) {
      sequential_block_pattern.dataFromJson(seqPatternJ, grid.cols, grid.rows);
    }
    activePattern().step(false, grid);
    grid.snapBrightness(invert);
  }

  void onRandomize(const RandomizeEvent& e) override {
    Module::onRandomize(e);
    pick_cable = true;
    invert = (random::uniform() >= 0.5f);
    color_id = LIGHT_COLORS[(int)(random::uniform() * LIGHT_COLORS_COUNT)].id;
    int new_rows =
        MIN_ROWS + (int)(random::uniform() * (MAX_ROWS - MIN_ROWS + 1));
    grid.resize(grid.cols, clamp(new_rows, MIN_ROWS, MAX_ROWS));
    grid.setColor(getLightColor());
    setLightChange(
        LIGHT_CHANGES[(int)(random::uniform() * LIGHT_CHANGES_COUNT)].id);
    randomizePattern();
  }

  /* How message passing and using works:
    * Chain propagation (processExpanderMessages()): Runs in process() (and
      processBypass() so a bypassed module in the middle doesn't break the
      chain).
    * Clicking "Copy settings to right" stamps a unique seq and sets an atomic
      request flag.
    * processExpanderMessages() pushes the message into
      rightExpander.module->leftExpander.producerMessage (when the right
      neighbor is a Blinkenlights) and calls requestMessageFlip().
    * Each downstream Blinkenlights
      sees the new seq on its leftExpander.consumerMessage, hands it off to the
      UI thread (BlinkenlightsWidget::step() -> applyIncomingMessage()) to
      safely update Color, Light Behavior, and Most Lights On, and immediately
      forwards the message to its own right neighbor — propagating across the
      entire contiguous row of Blinkenlights.
  */

  int getLightColorIndex() const {
    for (int i = 0; i < LIGHT_COLORS_COUNT; ++i) {
      if (color_id == LIGHT_COLORS[i].id) {
        return i;
      }
    }
    return 0;
  }

  int getLightChangeIndex() const {
    for (int i = 0; i < LIGHT_CHANGES_COUNT; ++i) {
      if (light_change_id == LIGHT_CHANGES[i].id) {
        return i;
      }
    }
    return 0;
  }

  bool hasRightBlinkenlights() {
    Module* right_module = getRightExpander().module;
    return right_module && right_module->model == modelBlinkenlights;
  }

  // Called by the menu code, and thus by the UI thread.
  void requestCopySettingsToRight() {
    // Set up message contents.
    outgoing_message.seq =
        next_blinkenlights_message_seq.fetch_add(1, std::memory_order_relaxed);
    outgoing_message.color_index = getLightColorIndex();
    outgoing_message.light_change_index = getLightChangeIndex();
    outgoing_message.rows = grid.rows;
    outgoing_message.invert = invert;
    // Tell module process() to do this.
    send_to_right_requested.store(true, std::memory_order_release);
  }

  void applyIncomingMessage() {
    if (incoming_message.color_index >= 0 &&
        incoming_message.color_index < LIGHT_COLORS_COUNT) {
      setLightColor(LIGHT_COLORS[incoming_message.color_index].id);
    }
    if (incoming_message.light_change_index >= 0 &&
        incoming_message.light_change_index < LIGHT_CHANGES_COUNT) {
      setLightChange(LIGHT_CHANGES[incoming_message.light_change_index].id);
    }
    invert = incoming_message.invert;
    setRows(incoming_message.rows);
  }

  void forwardMessageToRight(const BlinkenlightsMessage& msg) {
    Module* right_module = getRightExpander().module;
    if (right_module && right_module->model == modelBlinkenlights &&
        right_module->leftExpander.producerMessage) {
      BlinkenlightsMessage* right_producer =
          reinterpret_cast<BlinkenlightsMessage*>(
              right_module->leftExpander.producerMessage);
      *right_producer = msg;
      right_module->leftExpander.requestMessageFlip();
    }
  }

  void processExpanderMessages() {
    // This module is passing message to the right.
    if (send_to_right_requested.exchange(false, std::memory_order_acquire)) {
      // Tell Rack to send message rightward.
      forwardMessageToRight(outgoing_message);
    }

    // Did we get a message from the left?
    // I don't love that all this is happening in the audio thread, but it's
    // the only way to get access to the expander messages?
    Module* left_module = getLeftExpander().module;
    if (left_module && left_module->model == modelBlinkenlights &&
        leftExpander.consumerMessage) {
      const BlinkenlightsMessage* left_consumer =
          reinterpret_cast<const BlinkenlightsMessage*>(
              leftExpander.consumerMessage);
      if (left_consumer->seq != 0 && left_consumer->seq != last_received_seq) {
        // Message seen; apply and forward.
        last_received_seq = left_consumer->seq;
        incoming_message = *left_consumer;
        has_incoming_message.store(true, std::memory_order_release);
        // Propagate down the chain of contiguous Blinkenlights to the right.
        forwardMessageToRight(*left_consumer);
      }
    }
  }

  void processBypass(const ProcessArgs& args) override {
    processExpanderMessages();
  }

  void process(const ProcessArgs& args) override {
    // All cable checking and light updates are done in
    // BlinkenlightsWidget::step() so we don't burn audio thread CPU.
    // Only lightweight expander message forwarding runs here.
    processExpanderMessages();
  }
};

struct BlinkenlightsDisplay : Widget {
  Blinkenlights* module = nullptr;

#ifdef MEASURE_FRAME_TIME
  std::chrono::nanoseconds draw_time_nanos = std::chrono::nanoseconds(0);
  int draw_frame_count = 0;
#endif

  Rect getCellRect(int col, int row, int cols, int rows) const {
    const float margin_x = mm2px(3.0f);
    const float margin_y = mm2px(5.0f);
    const float gap_x = mm2px(2.5f);
    const float gap_y = mm2px(2.5f);

    float avail_w = std::max(1.f, box.size.x - 2.f * margin_x);
    float avail_h = std::max(1.f, box.size.y - 2.f * margin_y);

    float cell_w = std::max(1.f, (avail_w - gap_x * (cols - 1)) / cols);
    float cell_h = std::max(1.f, (avail_h - gap_y * (rows - 1)) / rows);

    float x = margin_x + col * (cell_w + gap_x);
    float y = margin_y + row * (cell_h + gap_y);
    return Rect(Vec(x, y), Vec(cell_w, cell_h));
  }

  void getGridDimensions(int& cols, int& rows) const {
    if (module) {
      cols = module->grid.cols;
      rows = module->grid.rows;
    } else {
      cols = Blinkenlights::DEFAULT_COLS;
      rows = Blinkenlights::DEFAULT_ROWS;
    }
  }

  // TODO: Consider writing to a FrameBuffer instead of drawing directly.
  // Layer 0: panel background and unlit rectangles (affected by room lights).
  void draw(const DrawArgs& args) override {
#ifdef MEASURE_FRAME_TIME
    auto start_time = std::chrono::high_resolution_clock::now();
#endif

    // Solid black panel background.
    nvgBeginPath(args.vg);
    nvgRect(args.vg, 0.f, 0.f, box.size.x, box.size.y);
    nvgFillColor(args.vg, nvgRGB(0, 0, 0));
    nvgFill(args.vg);

#ifdef MEASURE_FRAME_TIME
    auto elapsed = std::chrono::high_resolution_clock::now() - start_time;
    draw_time_nanos = draw_time_nanos + elapsed;
#endif
  }

  // Layer 1: emissive lit rectangles (stay bright when room lights are dimmed).
  void drawLayer(const DrawArgs& args, int layer) override {
    if (layer != 1) {
      return;
    }

#ifdef MEASURE_FRAME_TIME
    auto start_time = std::chrono::high_resolution_clock::now();
#endif

    int cols = 0;
    int rows = 0;
    getGridDimensions(cols, rows);
    if (cols > 0 && rows > 0) {
      const float corner_radius = mm2px(0.8f);
      // How far the soft halo extends beyond the lit rectangle.
      const float halo_feather = mm2px(3.5f);

      for (int col = 0; col < cols; ++col) {
        for (int row = 0; row < rows; ++row) {
          float brightness = 0.f;
          NVGcolor color = SCHEME_GREEN;
          if (module) {
            const LightCell& cell = module->grid.at(col, row);
            brightness = clamp(cell.brightness, 0.f, 1.f);
            color = cell.color;
          } else {
            // Static preview for the Module Browser.
            brightness = (col == 0 && row == 1) ? 1.f : 0.f;
          }

          if (brightness <= 0.f) {
            // Nothing to lightup here.
            continue;
          }

          Rect r = getCellRect(col, row, cols, rows);

          // Soft rectangular halo respecting Rack's haloBrightness setting.
          float halo_alpha = brightness * settings::haloBrightness;
          if (halo_alpha > 0.f) {
            NVGcolor inner = color;
            inner.a = halo_alpha;
            NVGcolor outer = color;
            outer.a = 0.f;
            NVGpaint glow =
                nvgBoxGradient(args.vg, r.pos.x, r.pos.y, r.size.x, r.size.y,
                               corner_radius, halo_feather, inner, outer);
            nvgBeginPath(args.vg);
            nvgRect(args.vg, r.pos.x - halo_feather, r.pos.y - halo_feather,
                    r.size.x + 2.f * halo_feather,
                    r.size.y + 2.f * halo_feather);
            nvgFillPaint(args.vg, glow);
            nvgFill(args.vg);
          }

          // Lit rectangle face.
          NVGcolor fill = color;
          fill.a = brightness;
          nvgBeginPath(args.vg);
          nvgRoundedRect(args.vg, r.pos.x, r.pos.y, r.size.x, r.size.y,
                         corner_radius);
          nvgFillColor(args.vg, fill);
          nvgFill(args.vg);
        }
      }
    }

#ifdef MEASURE_FRAME_TIME
    auto elapsed = std::chrono::high_resolution_clock::now() - start_time;
    draw_time_nanos = draw_time_nanos + elapsed;
    ++draw_frame_count;
    if (draw_frame_count >= 500) {
      double average_frame_time = draw_time_nanos.count() /
                                  (double)draw_frame_count /
                                  1000.0;  // Convert to microseconds.
      WARN("Blinkenlights average drawLayer() time after %d frames: %f us",
           draw_frame_count, average_frame_time);
      draw_frame_count = 0;
      draw_time_nanos = std::chrono::nanoseconds(0);
    }
#endif
  }
};

struct BlinkenlightsWidget : ModuleWidget {
  // Sometimes we pick a bad cable. This is the time in seconds to wait for a 0
  // -> 10V transition before picking a new cable.
  static constexpr double CABLE_TIMEOUT_SECONDS = 5.0;
  // If we simply cannot find a cable, then switch this often.
  static constexpr double FALLBACK_FRAME_SECONDS = 0.5;

  // If a cable is unchanging, add it here so we ignore it in the future.
  std::unordered_set<int64_t> ignored_cable_ids;
  double last_transition_time = 0.0;
  double last_step_time = 0.0;
  // For tracking 0.0->10.0 transitions.
  bool was_zero = false;

  BlinkenlightsDisplay* display = nullptr;

  BlinkenlightsWidget(Blinkenlights* module) {
    setModule(module);
    box.size =
        Vec(Blinkenlights::DEFAULT_WIDTH * RACK_GRID_WIDTH, RACK_GRID_HEIGHT);

    display = new BlinkenlightsDisplay();
    display->module = module;
    display->box.pos = Vec(0.f, 0.f);
    display->box.size = box.size;
    addChild(display);
  }

  void findCableToWatch(Blinkenlights* module) {
    if (!module) {
      return;
    }
    module->watched_cable_id = -1;
    last_transition_time = system::getTime();
    was_zero = false;
    if (!APP || !APP->scene || !APP->scene->rack) {
      return;
    }
    std::vector<CableWidget*> candidates;
    // Find all cables whose input value is currently 0.0 or 10.0.
    // This is a really crude filter for finding "beats" within the patch
    // to respond to.
    for (CableWidget* cw : APP->scene->rack->getCompleteCables()) {
      if (!cw || !cw->cable || ignored_cable_ids.count(cw->cable->id) > 0) {
        continue;
      }
      Cable* cable = cw->cable;
      if (cable->inputModule && cable->inputId >= 0) {
        float v = cable->inputModule->getInput(cable->inputId).getVoltage();
        if (std::fabs(v) < 1e-4f || std::fabs(v - 10.f) < 1e-4f) {
          candidates.push_back(cw);
        }
      }
    }

    // Pick a cable to monitor.
    if (!candidates.empty()) {
      int index = (int)std::floor(random::uniform() * candidates.size());
      if (index >= (int)candidates.size()) {
        index = (int)candidates.size() - 1;
      }
      Cable* cable = candidates[index]->cable;
      module->watched_cable_id = cable->id;
      float v = cable->inputModule->getInput(cable->inputId).getVoltage();
      was_zero = (std::fabs(v) < 1e-4f);
    }
  }

  void step() override {
    Blinkenlights* module = dynamic_cast<Blinkenlights*>(this->module);
    if (module && module->has_incoming_message.exchange(
                      false, std::memory_order_acquire)) {
      module->applyIncomingMessage();
    }
    if (module && !module->isBypassed()) {
      if (module->pick_cable) {
        module->pick_cable = false;
        findCableToWatch(module);
      }

      bool new_frame = false;
      double now = system::getTime();
      if (last_transition_time == 0.0) {
        last_transition_time = now;
      }
      float dt = 0.f;
      if (last_step_time > 0.0) {
        dt = clamp((float)(now - last_step_time), 0.f, 0.1f);
      }
      last_step_time = now;
      CableWidget* cw =
          (module->watched_cable_id >= 0 && APP && APP->scene &&
           APP->scene->rack)
              ? APP->scene->rack->getCable(module->watched_cable_id)
              : nullptr;
      if (cw && cw->isComplete() && cw->cable && cw->cable->inputModule &&
          cw->cable->inputId >= 0) {
        float v =
            cw->cable->inputModule->getInput(cw->cable->inputId).getVoltage();
        if (was_zero && std::fabs(v - 10.f) < 1e-4f) {
          // Did transition from 0.0 -> 10.0, move to new frame of the
          // animation.
          new_frame = true;
          was_zero = false;
          last_transition_time = now;
        } else {
          if (std::fabs(v) < 1e-4f) {
            was_zero = true;
          } else if (std::fabs(v - 10.f) >= 1e-4f) {
            was_zero = false;
          }
          if (now - last_transition_time > CABLE_TIMEOUT_SECONDS) {
            // Too long without a transition; ignore this cable for this run and
            // find another one.
            ignored_cable_ids.insert(module->watched_cable_id);
            findCableToWatch(module);
          }
        }
      } else {
        if (module->watched_cable_id >= 0) {
          // Saved or previously watched cable no longer exists; pick another.
          findCableToWatch(module);
        } else if (now - last_transition_time >= FALLBACK_FRAME_SECONDS) {
          // Fallback schedule when no matching cable is found.
          new_frame = true;
          last_transition_time = now;
        }
      }

      module->activePattern().step(new_frame, module->grid);
      module->grid.updateBrightness(dt, module->invert);
    }

    ModuleWidget::step();
  }

  void appendContextMenu(Menu* menu) override {
    Blinkenlights* module = dynamic_cast<Blinkenlights*>(this->module);
    if (!module) return;

    menu->addChild(new MenuSeparator);
    menu->addChild(createSubmenuItem("Color", "", [=](Menu* menu) {
      for (const NamedColor& entry : LIGHT_COLORS) {
        std::string id = entry.id;
        menu->addChild(createCheckMenuItem(
            entry.label, "", [=]() { return module->color_id == id; },
            [=]() { module->setLightColor(id); }));
      }
    }));
    menu->addChild(createSubmenuItem("Light Behavior", "", [=](Menu* menu) {
      for (const NamedLightChanges& entry : LIGHT_CHANGES) {
        std::string id = entry.id;
        menu->addChild(createCheckMenuItem(
            entry.name, "", [=]() { return module->light_change_id == id; },
            [=]() { module->setLightChange(id); }));
      }
    }));
    menu->addChild(createSubmenuItem("Rows", "", [=](Menu* menu) {
      for (int rows = Blinkenlights::MIN_ROWS; rows <= Blinkenlights::MAX_ROWS;
           ++rows) {
        menu->addChild(createCheckMenuItem(
            std::to_string(rows), "",
            [=]() { return module->grid.rows == rows; },
            [=]() { module->setRows(rows); }));
      }
    }));
    menu->addChild(
        createBoolPtrMenuItem("Most Lights On", "", &module->invert));
    menu->addChild(new MenuSeparator);
    MenuItem* copy_right_item =
        createMenuItem("Copy settings to right", "",
                       [=]() { module->requestCopySettingsToRight(); });
    copy_right_item->disabled = !module->hasRightBlinkenlights();
    menu->addChild(copy_right_item);
    menu->addChild(createMenuItem("Pick new cable to watch", "",
                                  [=]() { module->pick_cable = true; }));
    menu->addChild(createMenuItem("Randomize light pattern", "",
                                  [=]() { module->randomizePattern(); }));
  }
};

Model* modelBlinkenlights =
    createModel<Blinkenlights, BlinkenlightsWidget>("Blinkenlights");
