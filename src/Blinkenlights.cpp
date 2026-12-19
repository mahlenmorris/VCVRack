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
  bool logo_mask = false;
};

static std::atomic<uint64_t> next_blinkenlights_message_seq{1};

struct LightCell {
  // Logical on/off state (0..1) set by LightPattern. Since it takes time to get
  // to full bright/dark, we need to remember what we're headed to.
  float target = 0.f;
  // Current smoothed optical brightness (0..1) rendered by the display.
  float brightness = 0.f;
  NVGcolor color = SCHEME_WHITE;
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
  static constexpr int DEFAULT_ROWS = 8;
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
  std::string color_id = "white";
  std::string light_change_id = "incandescent";
  bool invert = true;
  bool logo_mask = false;
  // Cable whose output port we are watching, or -1 if have not found a good
  // cable yet.
  int64_t watched_cable_id = -1;
  // If set, need to select a cable to read from.
  bool pick_cable = true;

  // Audio-thread cable transition detection (published by UI thread, polled in
  // process() via APP->engine->getModule_NoLock so pointers can never dangle).
  static constexpr float WATCH_CHECK_INTERVAL_S =
      0.00025f;  // 0.25 ms (4x 1ms trigger)
  std::atomic<int64_t> watched_module_id{-1};
  std::atomic<int> watched_output_id{-1};
  std::atomic<bool> transition_detected{false};
  bool audio_was_zero = false;
  int64_t audio_last_module_id = -1;
  int audio_last_output_id = -1;
  int watch_sample_countdown = 0;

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
    // We intentionally only set logo_mask when user requests it.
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
    return SCHEME_WHITE;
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
    json_object_set_new(rootJ, "logo_mask", json_boolean(logo_mask));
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
    json_t* logoMaskJ = json_object_get(rootJ, "logo_mask");
    if (json_is_boolean(logoMaskJ)) {
      logo_mask = json_boolean_value(logoMaskJ);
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
    // We intentionally only set logo_mask when user requests it.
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

  bool hasLeftBlinkenlights() {
    Module* left_module = getLeftExpander().module;
    return left_module && left_module->model == modelBlinkenlights;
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
    outgoing_message.logo_mask = logo_mask;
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
    logo_mask = incoming_message.logo_mask;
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

  // Called by the UI thread to tell process() which module output to watch.
  void setWatchedOutput(int64_t mod_id, int out_id) {
    if (watched_module_id.load(std::memory_order_relaxed) == mod_id &&
        watched_output_id.load(std::memory_order_relaxed) == out_id) {
      return;
    }
    watched_module_id.store(-1, std::memory_order_release);
    watched_output_id.store(out_id, std::memory_order_relaxed);
    transition_detected.store(false, std::memory_order_relaxed);
    watched_module_id.store(mod_id, std::memory_order_release);
  }

  void processWatchedCable(const ProcessArgs& args) {
    // To conserve CPU, we don't query the port every sample.
    if (--watch_sample_countdown > 0) {
      return;
    }
    watch_sample_countdown =
        std::max(1, (int)(args.sampleRate * WATCH_CHECK_INTERVAL_S));

    // The ID of the source module driving the cable.
    int64_t mod_id = watched_module_id.load(std::memory_order_acquire);
    // The OUTPUT port within that module driving the cable.
    int out_id = watched_output_id.load(std::memory_order_relaxed);
    if (mod_id != audio_last_module_id || out_id != audio_last_output_id) {
      // We're watching a new port!
      audio_last_module_id = mod_id;
      audio_last_output_id = out_id;
      audio_was_zero = false;
    }
    if (mod_id < 0 || out_id < 0 || !APP || !APP->engine) {
      // For whatever reason, we cannot read the port.
      return;
    }

    Module* target = APP->engine->getModule_NoLock(mod_id);
    if (!target || out_id >= (int)target->outputs.size()) {
      return;
    }

    float v = target->outputs[out_id].getVoltage();
    if (audio_was_zero && std::fabs(v - 10.f) < 1e-4f) {
      transition_detected.store(true, std::memory_order_release);
      audio_was_zero = false;
    } else if (std::fabs(v) < 1e-4f) {
      audio_was_zero = true;
    } else if (std::fabs(v - 10.f) >= 1e-4f) {
      audio_was_zero = false;
    }
  }

  void processBypass(const ProcessArgs& args) override {
    processExpanderMessages();
  }

  void process(const ProcessArgs& args) override {
    // Light updates and cable selection are done in
    // BlinkenlightsWidget::step(). Only lightweight expander message forwarding
    // and 0->10V edge detection run here on the audio thread.
    processExpanderMessages();
    processWatchedCable(args);
  }
};

struct BlinkenlightsDisplay : Widget {
  Blinkenlights* module = nullptr;

#ifdef MEASURE_FRAME_TIME
  std::chrono::nanoseconds draw_time_nanos = std::chrono::nanoseconds(0);
  int draw_frame_count = 0;
#endif

  // Returns the actual content area available for lights.
  Rect getContentRect() const {
    const float margin_x = mm2px(3.0f);
    const float margin_y = mm2px(5.0f);
    float avail_w = std::max(1.f, box.size.x - 2.f * margin_x);
    float avail_h = std::max(1.f, box.size.y - 2.f * margin_y);
    return Rect(Vec(margin_x, margin_y), Vec(avail_w, avail_h));
  }

  // Returns the area of a single cell.
  Rect getCellRect(int col, int row, int cols, int rows) const {
    const float gap_x = mm2px(2.5f);
    const float gap_y = mm2px(2.5f);

    Rect content = getContentRect();
    float cell_w = std::max(1.f, (content.size.x - gap_x * (cols - 1)) / cols);
    float cell_h = std::max(1.f, (content.size.y - gap_y * (rows - 1)) / rows);

    float x = content.pos.x + col * (cell_w + gap_x);
    float y = content.pos.y + row * (cell_h + gap_y);
    return Rect(Vec(x, y), Vec(cell_w, cell_h));
  }

  // Clips a convex polygon against an axis-aligned Rect (Sutherland-Hodgman).
  // Returns the number of output vertices (0 if outside, at most 8 for a quad).
  // Only used for the logo-shaped lights.
  static int clipPolygonToRect(const Vec* in_pts, int in_count,
                               const Rect& cell_rect, Vec* out_pts) {
    // Each of the 4 rect edges can add at most 1 vertex to a convex polygon,
    // so a 4-vertex quad can produce at most 8 vertices; 12 leaves a small
    // safety margin (e.g. for up to 8-vertex inputs) while staying on the
    // stack with zero heap allocations.
    constexpr int MAX_VERTICES = 12;
    Vec buf_a[MAX_VERTICES];
    Vec buf_b[MAX_VERTICES];
    int count = std::min(in_count, MAX_VERTICES);
    for (int i = 0; i < count; ++i) {
      buf_a[i] = in_pts[i];
    }

    const float x0 = cell_rect.pos.x;
    const float x1 = cell_rect.pos.x + cell_rect.size.x;
    const float y0 = cell_rect.pos.y;
    const float y1 = cell_rect.pos.y + cell_rect.size.y;

    Vec* src = buf_a;
    Vec* dst = buf_b;
    for (int edge = 0; edge < 4 && count > 0; ++edge) {
      int dst_n = 0;
      Vec prev = src[count - 1];
      auto is_inside = [&](const Vec& p) -> bool {
        switch (edge) {
          case 0:
            return p.x >= x0;
          case 1:
            return p.x <= x1;
          case 2:
            return p.y >= y0;
          default:
            return p.y <= y1;
        }
      };
      auto intersect = [&](const Vec& a, const Vec& b) -> Vec {
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        float t = 0.f;
        switch (edge) {
          case 0:
            t = (std::fabs(dx) > 1e-6f) ? ((x0 - a.x) / dx) : 0.f;
            return Vec(x0, a.y + t * dy);
          case 1:
            t = (std::fabs(dx) > 1e-6f) ? ((x1 - a.x) / dx) : 0.f;
            return Vec(x1, a.y + t * dy);
          case 2:
            t = (std::fabs(dy) > 1e-6f) ? ((y0 - a.y) / dy) : 0.f;
            return Vec(a.x + t * dx, y0);
          default:
            t = (std::fabs(dy) > 1e-6f) ? ((y1 - a.y) / dy) : 0.f;
            return Vec(a.x + t * dx, y1);
        }
      };

      bool prev_in = is_inside(prev);
      for (int i = 0; i < count; ++i) {
        Vec curr = src[i];
        bool curr_in = is_inside(curr);
        if (curr_in) {
          if (!prev_in && dst_n < MAX_VERTICES) {
            dst[dst_n++] = intersect(prev, curr);
          }
          if (dst_n < 12) {
            dst[dst_n++] = curr;
          }
        } else if (prev_in && dst_n < MAX_VERTICES) {
          dst[dst_n++] = intersect(prev, curr);
        }
        prev = curr;
        prev_in = curr_in;
      }
      count = dst_n;
      std::swap(src, dst);
    }

    for (int i = 0; i < count; ++i) {
      out_pts[i] = src[i];
    }
    return count;
  }

  // Renders the more complicated polygons (i.e., not just simple rectangles)
  // that the logo-based lights create.
  static void drawLitPolygon(NVGcontext* vg, const Vec* pts, int count,
                             NVGcolor color, float brightness,
                             float corner_radius, float halo_feather) {
    if (count < 3) {
      return;
    }

    // Soft halo over the polygon's tight bounding box (single pass, matching
    // the rectangle mode).
    float halo_alpha = brightness * settings::haloBrightness;
    if (halo_alpha > 0.f) {
      float min_x = pts[0].x;
      float max_x = pts[0].x;
      float min_y = pts[0].y;
      float max_y = pts[0].y;
      for (int i = 1; i < count; ++i) {
        min_x = std::min(min_x, pts[i].x);
        max_x = std::max(max_x, pts[i].x);
        min_y = std::min(min_y, pts[i].y);
        max_y = std::max(max_y, pts[i].y);
      }
      float w = max_x - min_x;
      float h = max_y - min_y;
      NVGcolor inner = color;
      inner.a = halo_alpha;
      NVGcolor outer = color;
      outer.a = 0.f;
      NVGpaint glow = nvgBoxGradient(vg, min_x, min_y, w, h, corner_radius,
                                     halo_feather, inner, outer);
      nvgBeginPath(vg);
      nvgRect(vg, min_x - halo_feather, min_y - halo_feather,
              w + 2.f * halo_feather, h + 2.f * halo_feather);
      nvgFillPaint(vg, glow);
      nvgFill(vg);
    }

    // Lit polygon face.
    NVGcolor fill = color;
    fill.a = brightness;
    nvgBeginPath(vg);
    nvgMoveTo(vg, pts[0].x, pts[0].y);
    for (int i = 1; i < count; ++i) {
      nvgLineTo(vg, pts[i].x, pts[i].y);
    }
    nvgClosePath(vg);
    nvgFillColor(vg, fill);
    nvgFill(vg);
  }

  void getGridDimensions(int& cols, int& rows) const {
    if (module) {
      cols = module->grid.cols;
      rows = module->grid.rows;
    } else {
      cols = Blinkenlights::DEFAULT_COLS;
      rows = 8;  // Make the browser image interesting.
    }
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

      const bool use_logo_mask = (module && module->logo_mask);
      // Tilted "!" motif from Stochastic Telegraph panels (normalized to
      // content rect): two convex quads (stem and dot).
      Vec logo_quads[2][4];
      if (use_logo_mask) {
        static const float LOGO_NORM[2][4][2] = {
            // Stem (clockwise: top-left, top-right, bottom-right, bottom-left)
            {{0.0000f, 0.0174f},
             {0.5816f, 0.0000f},
             {0.8361f, 0.7146f},
             {0.3947f, 0.7278f}},
            // Dot (clockwise: top-left, top-right, bottom-right, bottom-left)
            {{0.4074f, 0.8606f},
             {0.9370f, 0.8448f},
             {1.0000f, 0.9842f},
             {0.4704f, 1.0000f}},
        };
        Rect content = getContentRect();
        for (int q = 0; q < 2; ++q) {
          for (int v = 0; v < 4; ++v) {
            logo_quads[q][v] =
                Vec(content.pos.x + LOGO_NORM[q][v][0] * content.size.x,
                    content.pos.y + LOGO_NORM[q][v][1] * content.size.y);
          }
        }
      }

      for (int col = 0; col < cols; ++col) {
        for (int row = 0; row < rows; ++row) {
          float brightness = 0.f;
          NVGcolor color = SCHEME_WHITE;
          if (module) {
            const LightCell& cell = module->grid.at(col, row);
            brightness = clamp(cell.brightness, 0.f, 1.f);
            color = cell.color;
          } else {
            // Static preview for the Module Browser.
            // Leave all but the second one on.
            brightness = (col == 0 && row == 1) ? 0.f : 1.f;
          }

          if (brightness <= 0.f) {
            // Nothing to lightup here.
            continue;
          }

          Rect cell_rect = getCellRect(col, row, cols, rows);

          if (use_logo_mask) {
            Vec clipped[12];
            for (int q = 0; q < 2; ++q) {
              int clipped_n =
                  clipPolygonToRect(logo_quads[q], 4, cell_rect, clipped);
              if (clipped_n >= 3) {
                drawLitPolygon(args.vg, clipped, clipped_n, color, brightness,
                               corner_radius, halo_feather);
              }
            }
            continue;
          }

          // Soft rectangular halo respecting Rack's haloBrightness setting.
          float halo_alpha = brightness * settings::haloBrightness;
          if (halo_alpha > 0.f) {
            NVGcolor inner = color;
            inner.a = halo_alpha;
            NVGcolor outer = color;
            outer.a = 0.f;
            NVGpaint glow = nvgBoxGradient(
                args.vg, cell_rect.pos.x, cell_rect.pos.y, cell_rect.size.x,
                cell_rect.size.y, corner_radius, halo_feather, inner, outer);
            nvgBeginPath(args.vg);
            nvgRect(args.vg, cell_rect.pos.x - halo_feather,
                    cell_rect.pos.y - halo_feather,
                    cell_rect.size.x + 2.f * halo_feather,
                    cell_rect.size.y + 2.f * halo_feather);
            nvgFillPaint(args.vg, glow);
            nvgFill(args.vg);
          }

          // Lit rectangle face.
          NVGcolor fill = color;
          fill.a = brightness;
          nvgBeginPath(args.vg);
          nvgRoundedRect(args.vg, cell_rect.pos.x, cell_rect.pos.y,
                         cell_rect.size.x, cell_rect.size.y, corner_radius);
          nvgFillColor(args.vg, fill);
          nvgFill(args.vg);
        }
      }
    }
    // With just the lights showing, the module browser image looks like a bug.
    // Let's put the name of the module on it.
    if (!module) {
      std::shared_ptr<Font> font = APP->window->loadFont(
          asset::plugin(pluginInstance, "fonts/RobotoSlab-Bold.ttf"));
      if (font) {
        // Match the tilt angle of the "!" motif stem (~84.4 degrees).
        const float angle = std::atan2(88.962f, 8.688f);
        nvgSave(args.vg);
        nvgTranslate(args.vg, box.size.x * 0.5f, box.size.y * 0.5f);
        nvgRotate(args.vg, angle);
        nvgFontSize(args.vg, 80.f);
        nvgFontFaceId(args.vg, font->handle);
        nvgTextAlign(args.vg, NVG_ALIGN_CENTER | NVG_ALIGN_MIDDLE);
        nvgFillColor(args.vg, SCHEME_ORANGE);
        nvgText(args.vg, 0.f, 0.f, "Blinkenlights", nullptr);
        nvgRestore(args.vg);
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
  double last_cable_search_time = 0.0;
  double last_step_time = 0.0;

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

  void draw(const DrawArgs& args) override {
    Blinkenlights* module = dynamic_cast<Blinkenlights*>(this->module);
    // Draw the solid black panel background here (outside ModuleWidget::draw's
    // internal scissor) with slight padding across shared Blinkenlights seams
    // and top/bottom rail edges so subpixel zoom rounding doesn't expose the
    // grey Rack rails.
    float pad_left = (module && module->hasLeftBlinkenlights()) ? 1.f : 0.f;
    float pad_right = (module && module->hasRightBlinkenlights()) ? 1.f : 0.f;
    float pad_y = module ? 0.5f : 0.f;
    nvgShapeAntiAlias(args.vg, 0);
    nvgBeginPath(args.vg);
    nvgRect(args.vg, -pad_left, -pad_y, box.size.x + pad_left + pad_right,
            box.size.y + 2.f * pad_y);
    nvgFillColor(args.vg, nvgRGB(0, 0, 0));
    nvgFill(args.vg);
    nvgShapeAntiAlias(args.vg, 1);

    ModuleWidget::draw(args);
  }

  void findCableToWatch(Blinkenlights* module) {
    if (!module) {
      return;
    }
    module->watched_cable_id = -1;
    module->setWatchedOutput(-1, -1);
    double now = system::getTime();
    last_cable_search_time = now;
    if (!APP || !APP->scene || !APP->scene->rack) {
      return;
    }
    std::vector<CableWidget*> candidates;
    // Find all cables whose output value is currently 0.0 or 10.0.
    // This is a really crude filter for finding "beats" within the patch
    // to respond to.
    for (CableWidget* cw : APP->scene->rack->getCompleteCables()) {
      if (!cw || !cw->cable || ignored_cable_ids.count(cw->cable->id) > 0) {
        continue;
      }
      Cable* cable = cw->cable;
      if (cable->outputModule && cable->outputId >= 0) {
        float v = cable->outputModule->getOutput(cable->outputId).getVoltage();
        if (std::fabs(v) < 1e-4f || std::fabs(v - 10.f) < 1e-4f) {
          // If value is (very close to) 0V or 10, we'll consider it.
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
      module->setWatchedOutput(cable->outputModule->id, cable->outputId);
      last_transition_time = now;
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
      if (cw && cw->isComplete() && cw->cable && cw->cable->outputModule &&
          cw->cable->outputId >= 0) {
        module->setWatchedOutput(cw->cable->outputModule->id,
                                 cw->cable->outputId);
        if (module->transition_detected.exchange(false,
                                                 std::memory_order_acquire)) {
          // Audio thread detected a 0.0 -> 10.0 transition.
          new_frame = true;
          last_transition_time = now;
        } else if (now - last_transition_time > CABLE_TIMEOUT_SECONDS) {
          // Too long without a transition; ignore this cable for this run and
          // find another one.
          ignored_cable_ids.insert(module->watched_cable_id);
          findCableToWatch(module);
        }
      } else {
        module->setWatchedOutput(-1, -1);
        if (module->watched_cable_id >= 0) {
          // Saved or previously watched cable no longer exists; pick another.
          findCableToWatch(module);
        } else {
          if (now - last_cable_search_time >= CABLE_TIMEOUT_SECONDS) {
            // Periodically check for newly added cables while in fallback mode.
            findCableToWatch(module);
          }
          if (module->watched_cable_id < 0 &&
              now - last_transition_time >= FALLBACK_FRAME_SECONDS) {
            // Fallback schedule when no matching cable is found.
            new_frame = true;
            last_transition_time = now;
          }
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
    menu->addChild(
        createBoolPtrMenuItem("Stochastic (!) Mode", "", &module->logo_mask));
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
