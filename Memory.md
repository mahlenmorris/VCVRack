# The Memory modules for VCV Rack
A set of related modules for use with VCV Rack 2.0. They combine to form ensembles of
recording and playback of audio. Forms an inverted tape machine, with a motionless
recording medium (a Memory or MemoryCV) and playback and recording heads that move independently within it.

![Memory Modules image](images/MemoryFamilySameHeight.png)

* [Memory](#memory): The module containing the audio. Can be wiped clean
and resized. *Always* the left-most module in any Memory ensemble.
* [MemoryCV](#memorycv): The module containing control voltage signals. Can be wiped clean
and resized. *Always* the left-most module in any MemoryCV ensemble. Requires less RAM than a Memory, and both L and R are polyphonic.
* [Depict](#depict): Visualizes the contents of the Memory and the movement of the heads within it.
* [Embellish](#embellish): Records stereo signals sent to it, but simultaneously plays back the
audio signal under the head. This makes sound-on-sound, effects passes, and the building up of
sound over time straightforward.
* [Brainwash](#brainwash): Records stereo signals sent to it internally while RECORD is set, overwriting the entirety of Memory when RECORD is released.
* [Ruminate](#ruminate): Plays back audio buffer at a large variety of speeds, most easily over the whole Memory.
* [Fixation](#fixation): Also plays back audio from the Memory, but with an emphasis on playing smaller sections and with repetition.

The documentation for the *other* Stochastic Telegraph modules can [be found here](README.md).

# Explanatory and Demonstration Videos

Omri Cohen has made [a 34 minute tour-de-force video](https://www.youtube.com/watch?v=JyQDlhEvEPA) that explains these modules and many, many interesting techniques for combining them. I highly recommend it.

## My Videos

My own 15 minute video demonstrating some use cases [is here](https://youtu.be/EKoMFsSqUo4). (Note that this was recorded before Fixation and Brainwash existed.) It demonstrates these simple patches:
* [Introduction](examples/Memory%20-%20ensemble%20basics.vcv)
* [First Guitar Example](examples/Memory%20-%20guitar%20samples.vcv)
* [Square Wave and Delay](examples/Memory%20-%20Delay%20Pass%20over%20Square%20Wave.vcv)
* [Guitar Beat](examples/Memory%20-%20guitar%20sample%20beat.vcv)
* [Live Recording](examples/Memory%20-%20record%20live.vcv)

These later videos I've made demonstrate some other features of these modules:
* [Fade on Move menu option](https://www.youtube.com/watch?v=dOsupn0-Mxw)
* [V/Oct SPEED menu option](https://www.youtube.com/watch?v=kGKmS2WjqIs)
* [Loading Files into Memory](https://www.youtube.com/watch?v=MvuQLtUkY4w)
* [Loading and Saving in Memory](https://www.youtube.com/watch?v=fw6dk4pGn1s)

And these videos discuss Fixation in particular:
* [Playing sections of Memory](https://www.youtube.com/watch?v=nDcjS6hz9qE)
* [Fixation as Highly Controllable Granular Synth](https://www.youtube.com/watch?v=jzkOs-odrig)
* [Playing Melodies with Short Samples](https://www.youtube.com/watch?v=rDCgencIVIY)

## Other People's Videos

In addition to [Omri Cohen](https://www.youtube.com/@OmriCohen-Music)'s [video about Memory](https://www.youtube.com/watch?v=JyQDlhEvEPA), here's a couple of his [shorter](https://www.youtube.com/watch?v=WQ9XN9qqOYI&t=14s) [demonstrations](https://www.youtube.com/watch?v=AjKC7IPgZZM&t=767s). And here's a short demo of his regarding the [MemoryCV module in particular](https://www.youtube.com/watch?v=r3QMHA-M_ZM&t=40s).

Here's a demonstration of a technique for [glitching a drum loop](https://youtu.be/kz3D2xjEqnY?si=AGD7G_KlP6RZ8WRJ) using the CURRENT from a Ruminate as a phasor that guides other phasors, by [AndreyaMakesMusic](https://www.youtube.com/@andreyamakesmusic). [This video](https://www.youtube.com/watch?v=auDa_udrQtA) showcases a [technique for adding musical color](https://community.vcvrack.com/t/modular-percussion-fx/25769) to a frame drum being played live by [Jacobus Thiele](https://www.youtube.com/@jacobusthiele5286). 

# The Memory Ensemble
A Memory/MemoryCV ensemble is a set of at least some of these modules next to each other (like extensions). The modules in a single ensemble can be in any order from left-to-right, with the exception that the required Memory or MemoryCV module is always the left-most module.

Each non-Memory module has a small light near the top edge of the module; when a module is connected to a Memory (by being in a group of these modules), then its light will be lit. For some modules, that light will be a color; that color is the same as the color that will be shown for the module in the Depict visualizer.

![Connecting](images/ConnectedTall.png)

A typical starting place for a Memory Ensemble is one each of:
* [Memory](#memory) or [MemoryCV](#memorycv) - the storage for the audio (or CV) data.
* [Embellish](#embellish) or [Brainwash](#brainwash) - writes audio (or CV) to Memory/MemoryCV. But a Memory can load audio from a .WAV file, so not strictly required.
* [Ruminate](#ruminate) or [Fixation](#fixation) - Plays the content of the Memory/MemoryCV.
* [Depict](#depict) - Visualizer for the state of Memory/MemoryCV and the movement of the Embellish, Ruminate, and Fixation heads. Not required, but really helpful to understand what's happening.

![Line Break image](images/Separator.png)

# Memory
The basis of any Memory ensemble dealing with audio signals is exactly one Memory module. Whichever Memory module is closest to the left side of the other modules in the ensemble is the one used by the ensemble.

A Memory by itself cannot play or record audio. It is solely where the stereo audio data is stored and can be retrieved.

### Video Demos
* [Loading Files into Memory](https://www.youtube.com/watch?v=MvuQLtUkY4w)
* [Loading and Saving in Memory](https://www.youtube.com/watch?v=fw6dk4pGn1s)

There are *many* more videos for these modules listed at [the top of this manual](#the-memory-modules-for-vcv-rack).

### Position and signal voltage
There are knobs, inputs, and outputs that all correspond to positions within the Memory. Since there is no standard way to send a "time" within VCV, and especially since
Memory buffers can be quite a bit larger than 10 seconds, I decided to just map 0-10 to whatever the length of the buffer is. All of them work the same way:
* They range in values from 0.0V to just under 10.0V. Values outside that range will wrap around, hence 10.0V is the same as 0.0V.
* 0.0V is the beginning of the Memory buffer. It appears at the bottom of the Depict display.
* Values close to 10.0V will be at the end.
* Some modules have the option of treating the buffer as a loop seamlessly joined at beginning and end, or as a bounded region. See the **Behavior at ends** menu option or the BOUNCE button on those modules.

### Notes on Sample Rate
* The Memory is storing its data at whatever the VCV sample rate was when the module was first created or whatever the VCV sample rate was when the Memory module was last RESET. Changing the VCV Sample Rate will not update the sample rate of the Memory, which will result in playback of audio to be distorted (sped up or slowed down) by the difference in Memory's rate and the current VCV rate.
* Memory modules can consume *a lot* of your computer's RAM when running. The higher the LENGTH, the more data Memory will be storing. The larger the VCV Sample Rate, the more data Memory will be storing. A single Memory set to 1000 seconds (i.e., 16m 40s) at a Sample Rate of 48 kHz is using 366 MB of RAM.

### Controls

#### Drag and Drop
You can drag a .wav or .csv file from your OS's file browser and drop it onto the Memory module; this will cause that file to be immediately loaded by Memory.

#### WIPE Input and Button
Pressing the button or sending a trigger to the WIPE input will keep the length of the Memory the same, but reset all of the values within it to 0.0V.
#### LENGTH Knob
The length of the Memory audio buffer, in seconds, ranging from 1 - 1000. Changes do not take effect until the RESET button is pressed.
#### LENGTH Output
The output sends out a steady signal, which is simply the number of seconds in the current Memory.

The display above the port is the length of the buffer in seconds and hundredths of a second (e.g., 15.00), unless the Memory is longer than 60 seconds, in which case it displays it in minutes and seconds (e.g., 3:14).
#### RESET Button
Gets rid of the previous audio buffer, creates a new one of LENGTH seconds, then sets it to 0.0V.
#### LOAD Tipsy Input
**The LOAD input takes *only* [Tipsy](https://github.com/baconpaul/tipsy-encoder) inputs. Tipsy is a way to send text over a VCV Rack cable; currently, the only module that can send controllable Tipsy text is
[BASICally](BASICally.md) (see the "print()" command).**

The LOAD input can accept two different types of textual messages:
* A file name, or path and a filename
* * For example, ``foo.csv``, or ``sub/directory/bar.wav``
* * This is assumed to be relative to the Load Folder you set in the menu.
For example, if the Load Folder is set to ``/my sounds``, then sending ``drums/snare.wav`` to the LOAD input will cause Memory to immediately
replace the Memory's contents with the audio from ``/my sounds/drums/snare.wav``, if that file exists.
* ``#N``, where N is some integer number
* * For example, ``#0``, ``#12``, ``#776``
* * In this case, the Nth file (zero-indexed) in the Load Folder will be loaded, wrapping around to the beginning if N is larger than the number of files.
So if your Load Folder contained the three files, ``apple.wav``, ``banana.wav``, and ``chocolate.wav``, then ``#0``, ``#3``, and ``#6`` would all refer to ``apple.wav``.
* * This simple example patch for [previewing WAV files in a directory](https://patchstorage.com/wav-file-explorer/) demonstrates this ability.
* * This means that a BASICally program like the following will load a random file in the Load Folder every time IN1 sees a trigger.
![Memory Example - Load Random File](images/LoadRandomFile.png)
#### LOAD Completion Output
Loading a file takes an amount of time that is hard to predict, since the file can be on an SSD, a spinning hard drive, or a network or cloud drive. And larger
files take longer to read than shorter ones. To help synchronize events that need to happen *after* the file has loaded, this output is provided.

Any time that a file load is completed, no matter how it was started (via the menu or the Tipsy input) and no matter if it succeeds or fails (like if the named
file doesn't exist or isn't a readable .wav file), when it has completed, a trigger will come out of this output.
#### SAVE Tipsy Input
**The SAVE input takes *only* Tipsy inputs. Tipsy is a way to send text over a VCV Rack cable; currently, the only module that can send useful Tipsy data is
[BASICally](BASICally.md) (see the "print()" command).**

The SAVE input can accept:
* A file name, or path and a filename
* * For example, ``foo.wav``, or ``sub/directory/bar.csv``
* * This is assumed to be relative to the Save Folder you set in the menu.
For example, if the Save Folder is set to ``/my sounds``, then sending ``drums/snare.wav`` to the SAVE input will cause Memory to immediately
save the Memory's contents to the file ``/my sounds/drums/snare.wav``. Note that this will fail if the folder ``/my sounds/drums`` doesn't already exist; Memory
will not create new sub-folders. Also note, **Memory will happily overwrite an already existing file, and cannot ask you to confirm if that's what you want.**
#### SAVE Completion Output
Saving a file takes an amount of time that is hard to predict, since the file can be on an SSD, a spinning hard drive, or a network or cloud drive. And larger
files take longer to save than shorter ones. To help synchronize events that need to happen *after* the file has been saved, this output is provided.

Any time that a file save is completed, no matter how it was started (via the menu or the Tipsy input) and no matter if it succeeds or fails (like if the named
folder doesn't exist or can't be written to), when it has completed, a trigger will come out of this output.
#### LOG Tipsy Output
If you want to see a human-readable log of load and save events, a cable from this output to one of the TEXTn inputs of the TTY module will show you
any messages it has, including the length of files it reads in. This is especially useful if files aren't loading or saving as you expect.

### Menu Options
#### Autoload most recent file when this module starts
If set, when the patch is loaded (or even when the module is duplicated), it will attempt to load in the last file that was loaded.
#### Reload most recent file now
Immediately loads into Memory the last file this module loaded. What file that is
will be shown by the **Current:** items in the Directory and File parts of the menu.
#### Most Recently Used Directories
This shows a submenu of the twenty directories most recently used by any Memory module.
#### (Loading) Pick via Directory Selector...
Using the OS file browser, select a directory to load audio files from. Once this is done, the "Pick file from Loading Directory" submenu will be populated with all of the WAV and [CSV](#csv-files) files it can load. Any inputs to the
LOAD Tipsy input will be relative to this directory.  
#### Pick file from Loading directory
Once the Load Folder has been selected, any files Memory thinks it can read (currently only .WAV and .CSV files) will be listed in this submenu, and selecting one will immediately load it into the Memory.
#### Pick file via dialog...
Using the OS file browser, select a WAV or [CSV](#csv-files) file to load into Memory immediately.  
#### (Saving) Pick via Directory Selector...
Select a folder to Save WAV or [CSV](#csv-files) files to. Once this is done, any inputs to the SAVE Tipsy input will be relative to this folder.  
#### Save to WAV File...
A standard dialog box to save files will appear. The entire current contents of the Memory buffer will be saved as a WAV file.
#### Save to CSV File...
A standard dialog box to save files will appear. The entire current contents of the Memory buffer will be saved as [a CSV file](#csv-files). Note that CSV files cannot be edited or played back by audio software, so the recommendation is to save Memory to WAV files.

### Known Limitations
* Putting noise into the LOAD or SAVE Tipsy inputs can crash VCV Rack.

# MemoryCV
The basis of a MemoryCV ensemble dealing with CV signals is exactly one MemoryCV module. Whichever MemoryCV module is closest to the left side of the other modules in the ensemble is the one used by the ensemble.

A MemoryCV by itself cannot play or record control voltage signals. It is solely where the CV data signals are stored and can be retrieved.

Unlike Memory, MemoryCV can store polyphonic data. Both the L and R inputs and outputs of modules connected to a MemoryCV can store up to 16 channels of CV data. So, for example, the V/Oct and Gate signals from a polyphonic keyboard can be recorded to a MemoryCV, saved to either a .wav or .csv file, and then loaded back into the same or another MemoryCV.

### Video Demos
*  [Omri Cohen](https://www.youtube.com/@OmriCohen-Music)'s short demo regarding the [MemoryCV module](https://www.youtube.com/watch?v=r3QMHA-M_ZM&t=40s).

### Position and signal voltage
There are knobs, inputs, and outputs that all correspond to positions within the MemoryCV. Since there is no standard way to send a "time" within VCV, and especially since
MemoryCV buffers can be quite a bit larger than 10 seconds, I decided to just map 0-10 to whatever the length of the buffer is. All of them work the same way:
* They range in values from 0.0V to just under 10.0V. Values outside that range will wrap around, hence 10.0V is the same as 0.0V.
* 0.0V is the beginning of the MemoryCV buffer. It appears at the bottom of the Depict display.
* Values close to but not quite 10.0V will be at the end (the top of the Depict display).
* Some modules have the option of treating the buffer as a loop seamlessly joined at beginning and end, or as a bounded region. See the **Behavior at ends** menu option or the BOUNCE button on those modules.

### Notes on Sample Rate
* The MemoryCV is storing its data at 1000Hz; i.e., 1000 samples per second. This value is somewhat arbitrarily chosen, but I feel should be more than detailed enough for any CV signal.
* MemoryCV modules can consume a bit of your computer's RAM when running. The higher the LENGTH, the more data MemoryCV will be storing. Because both L and R can have up to 16 channels of polyphony, this does get multiplied by 32.  Thus a single MemoryCV set to 1000 seconds (i.e., 16m 40s) is using 128 MB of RAM.

### Controls

#### Drag and Drop
You can drag a .wav or .csv file from your OS's file browser and drop it onto the MemoryCV module; this will cause that file to be immediately loaded by MemoryCV.

#### WIPE Input and Button
Pressing the button or sending a trigger to the WIPE input will keep the length of the MemoryCV the same, but reset all of the values within it to 0.0V.
#### LENGTH Knob
The length of the MemoryCV buffer, in seconds, ranging from 1 - 1000. Changes do not take effect until the RESET button is pressed.
#### LENGTH Output
The output sends out a steady signal, which is simply the number of seconds in the current Memory.

The display above the port is the length of the buffer in seconds and hundredths of a second (e.g., 15.00), unless the MemoryCV is longer than 60 seconds, in which case it displays it in minutes and seconds (e.g., 3:14).
#### RESET Button
Gets rid of the previous buffer, creates a new one of LENGTH seconds, then sets it to 0.0V.
#### LOAD Tipsy Input
**The LOAD input takes *only* [Tipsy](https://github.com/baconpaul/tipsy-encoder) inputs. Tipsy is a way to send text over a VCV Rack cable; currently, the only module that can send controllable Tipsy text is
[BASICally](BASICally.md) (see the "print()" command).**

Like the Memory module, MemoryCV can load CV as WAV or [CSV](#csv-files) files. See more explanation in the [Memory section](#load-tipsy-input).
#### SAVE Tipsy Input
**The SAVE input takes *only* Tipsy inputs. Tipsy is a way to send text over a VCV Rack cable; currently, the only module that can send useful Tipsy data is
[BASICally](BASICally.md) (see the "print()" command).**

Like the Memory module, MemoryCV can save CV as WAV or [CSV](#csv-files) files. See more explanation in the [Memory section](#save-tipsy-input).

#### LOG Tipsy Output
If you want to see a human-readable log of load and save events, a cable from this output to one of the TEXTn inputs of the TTY module will show you
any messages it has, including the length of files it reads in. This is especially useful if files aren't loading or saving as you expect.

### Menu Options
#### Autoload most recent file when this module starts
If set, when the patch is loaded (or even when the module is duplicated), it will attempt to load in the last file that was loaded.
#### Reload most recent file now
Immediately loads into MemoryCV the last file this module loaded. What file that is
will be shown by the **Current:** items in the Directory and File parts of the menu.
#### Most Recently Used Directories
This shows a submenu of the twenty directories most recently used by any MemoryCV module.
#### Pick via Directory Selector...
Using the OS file browser, select a directory to load audio files from. Once this is done, the "Pick file from Loading Directory" submenu will be populated with all of the WAV and [CSV](#csv-files) files it can load. Any inputs to the
LOAD Tipsy input will be relative to this directory.  
#### Pick file from Loading directory
Once the Load Folder has been selected, any files MemoryCV thinks it can read (currently only .WAV and .CSV files) will be listed in this submenu, and selecting one will immediately load it into the Memory.
#### Pick file via dialog...
Using the OS file browser, select a WAV or [CSV](#csv-files) file to load into MemoryCV immediately.  
#### Pick via Directory Selector...
Select a folder to Save WAV or [CSV](#csv-files) files to. Once this is done, any inputs to the SAVE Tipsy input will be relative to this folder.  
#### Save to WAV File...
A standard dialog box to save files will appear. The entire current contents of the MemoryCV buffer will be saved as a WAV file.

Note that if either of the L or R inputs were polyphonic, then the saved WAV file will have that polyphony preserved; the same is true of any subsequent loads of that WAV file. It's entirely possible that not every program will be able to correctly interpret multi-channel WAV files, though Audacity can. Of course, since this is probably CV data, it's not all that interesting as an audio-to-your-ears source anyway.
#### Save to CSV File...
A standard dialog box to save files will appear. The entire current contents of the MemoryCV buffer will be saved as [a CSV file](#csv-files). Note that WAV files are typically smaller than the corresponding [CSV files](#csv-files), and that CSV files cannot be edited or played back by audio software. But CSV does make it easy to *precisely* edit CV signals in a text editor, spreadsheet editor, or with another program.

### Related Modules
* T's [Spellbook](https://library.vcvrack.com/TMT/Spellbook) can also do textfile-to-signal conversion, uses a more versatile syntax than just numbers, and outputs 16 channels. 

### Known Limitations
* Putting noise into the LOAD or SAVE Tipsy inputs can crash VCV Rack.

# Brainwash
Brainwash records audio (or CV, if attached to a MemoryCV) for a bounded length of time. When that length of time is complete, what was recorded becomes the new contents of the attached Memory/MemoryCV. A Brainwash can record no more than sixty seconds of audio; if RECORD is engaged for longer than that, then the Memory/MemoryCV will become the last 60 seconds the Brainwash heard.

More than one Brainwash can be used in the same ensemble, but ending recording of two or more Brainwashes at roughly the same time has *unpredictable* results.

### Uses
* To record audio (from the L and R inputs) onto the Memory, replacing the entire contents of the Memory (and changing the length of the Memory).
* To record a polyphonic MIDI performance to a MemoryCV, put the V/Oct on the R input, the Gates on the L. 
* To record the path you are drawing with a Venn or Twixt module, allowing you to play it back at different speeds and save it to disk.
* Wiggle a knob or slider, then play it back as often as you like, however you like. 

### Controls common to all three ways to record

#### L & R Input
The Left and Right inputs that are saved and sent to the Memory/MemoryCV. For MemoryCV, these can be polyphonic.

#### CANCEL Button
At the top of the module is a large red **CANCEL** button. It lights up whenever any of the three recording modes is actively recording. Pressing **CANCEL** while recording immediately stops the recording and discards the take without replacing the contents of the attached Memory/MemoryCV.

There are three ways to record:

## 1. Record during Gate or while button is lit

The simplest way. Press RECORD, play, press RECORD again.

### Controls
#### RECORD Input
Accepts a gate signal.
* While the signal is high, Brainwash will record the audio entering through the L & R inputs.
* When the signal goes low, whatever was recorded becomes the new contents of the Memory.
#### RECORD Button
A latched button to manually control recording.
* Clicked the first time, the button will light up and any signal received from L and R will be stored inside Brainwash.
* Clicked again, and the button will go dark. Whatever was recorded becomes the entire contents of Memory, and changes the length of Memory to be whatever the recorded length was.

## 2. Record for COUNT CLOCK triggers.
The sequence is as follows:
* Arm the recording process using either a trigger to the ARM Input or pushing the ARM Button.
* When the next trigger arrives at CLOCK Input, recording starts.
* The recording stops when COUNT clock triggers have occurred. If COUNT is not an integer (e.g., 0.5), then recording will stop after 0.5 of the most recent CLOCK interval has completed. This can create some interesting polyrhythmic options.
* Whatever was recorded becomes the new contents of the Memory/MemoryCV.
* Clicking the ARM Button before the recording has finished cancels the recording.

### Controls
#### COUNT Knob
Number of CLOCK intervals to record for.

#### CLOCK Input
* When ARMed, the first trigger to this Input will start the recording process.
* While recording, further triggers to this Input will advance the number of elapsed CLOCK inputs until it exceeds the value of COUNT. 

#### ARM Input
A trigger to this Input will arm the recording, which will commence with the next CLOCK. If the ARM and CLOCK Input are sent at the same moment, then
recording will start immediately.

#### ARM Button
Like the ARM Input, pressing this will arm the recording process, awaiting the next CLOCK trigger. If already armed or recording, you can press this again to cancel.

## 3. Signal Activated Recording (SAR).
The sequence is as follows:
* Activate SAR using either a trigger to the SAR Input or pushing the SAR Button.
* Brainwash waits until the signal on the L or R input exceeds the THRESH voltage (or, for MemoryCV when the menu option is enabled, changes by more than THRESH).
* A 10ms pre-roll buffer is maintained while waiting so fast attack transients are preserved.
* Once recording begins, it continues until the signal has remained silent (or unchanging) for STOP AFTER seconds.
* When STOP AFTER seconds of silence have elapsed, that trailing silence is removed and the recorded signal becomes the new contents of the Memory/MemoryCV.
* Clicking the SAR Button (or the CANCEL button) before the recording has finished cancels the take without replacing the Memory/MemoryCV contents.

### Controls
#### THRESH Knob
The voltage threshold (0.0V to 1.0V) used to detect when the input signal starts and when it is considered silent (or unchanging).

#### STOP AFTER Knob
The duration of silence (0.05s to 10.0s) required to end the recording. This ending silence is trimmed from the final recording.

#### SAR Input
A trigger to this Input activates Signal Activated Recording.

#### SAR Button
Pressing this activates Signal Activated Recording. Pressing it again while waiting for a signal or while recording cancels the recording without saving.

### Menu Options
#### MemoryCV SAR stops when
When Brainwash is connected to a MemoryCV, this submenu chooses how SAR detects signal activity and silence (using THRESH as the tolerance):
* **All values zero for STOP AFTER seconds** - Starts when any L or R channel exceeds THRESH from 0V, and stops when all L and R channels stay within THRESH of 0V for STOP AFTER seconds.
* **L values zero for STOP AFTER seconds** - Starts when any L channel exceeds THRESH from 0V, and stops when all L channels stay within THRESH of 0V for STOP AFTER seconds (R is recorded, but ignored for start/stop detection).
* **R values zero for STOP AFTER seconds** - Starts when any R channel exceeds THRESH from 0V, and stops when all R channels stay within THRESH of 0V for STOP AFTER seconds (L is recorded, but ignored for start/stop detection). This is useful when recording V/Oct + GATE; if GATE is the R channel, then SAR only ends when notes are no longer being played.
* **All values unchanged for STOP AFTER seconds** (default) - Starts when any L or R channel moves by more than THRESH from its resting voltage, and stops when all L and R channels remain within THRESH of their last changed value for STOP AFTER seconds.


### Bypass Behavior
If Bypass is enabled, Brainwash will stop recording internally.

# Depict
A module for displaying both a representation of the audio data in Memory (or CV data in MemoryCV) and showing the positions of the Embellish, Fixation, and Ruminate heads.

You can have multiple Depict modules in the same ensemble; they will show identical information.

A Depict can be stretched wider by the handle on the right side. This is most useful when Depict is attached to a MemoryCV holding polyphonic signals.

![Depict at three different widths](images/DepictThreeWidths.png)

### Example

![Depict Example](images/DepictExample.png)
Depict's display has a few parts to it, shown here:
* The grey center spine shows the peak amplitudes for both the left and right channels of audio data
within the Memory, with the left channel extending from the white centerline to the left, and the right channel extending from the white centerline to the right.
* The number at the top left displays the current scaling level; in this case, indicating that a line reaching all the way to the edge would be at 5V. This display auto scales up and down to ensure that the highest value in the data is visible (up to 50V).
* The waveform is drawn from beginning (the 0.0V position voltage at the bottom) to end (the 10.0V position voltage at the top). These position voltages are meaningful to the SET, INITIAL, and CURRENT values in Embellish and Ruminate, and the POSITION in Fixation.
* **Ruminate** playback heads start from the left-hand edge and are drawn to the right, in the color of the light on its corresponding module. The left-to-right position of the line suggests the position within the ensemble where Ruminate is located. Note how the end point of the blue Ruminate line is in the middle, much as the blue Ruminate is in the middle of the ensemble.
* **Fixation** playback heads are short lines not connected to either edge, in the color of the light on its corresponding module. The left-to-right position of the line suggests the position within the ensemble where Fixation is located. Note how the position of the yellow Fixation line is to the right, much as the yellow Fixation is the right-most module in the ensemble.
* * Though not shown in this example, when Fixation is using the LENGTH parameters, Depict will highlight the next section to be played by Fixation given its current inputs.
* **Embellish** recording heads start from the right-hand edge and are drawn to the left, in the color of the light on its corresponding module. Again, the left-to-right position of the line suggests the position within the ensemble where Embellish is located. The end point of the red Embellish line is to the left of the other endpoints, as it is the left-most module.

When attached to a MemoryCV, Depict shows CV curves instead of amplitudes, and the L and R channels can have different scaling, to better show the details.

![Depict CV Example](images/DepictCVExample.png)

# Embellish
Embellish is used to record audio onto a Memory. Embellish represents a playback and record head that can be moved freely over the length of the audio buffer.

More than one Embellish can be used in the same ensemble.
### Uses
* To record audio onto the Memory, use the IN (Left and Right) inputs.
* To facilitate sound-on-sound techniques and other novel techniques of manipulation, there are OUT (Left and Right) outputs, which can be routed to any processing you desire and then routed back to the IN inputs.
* * For additively adding layers of audio onto a Memory in tape-looping style, route the OUTs to a mixer, add the new audio to the mixer, and send the results to the INs. To avoid uncontrolled signal gain over time, you may wish to slightly lower the levels on the audio from the OUTs or add compression/limiting before sending to the INs.
* * * You can even use panning within the mixer to, say, put the new audio in one position and the previous audio in another.
* * Alternatively (or additionally!), you can use an Embellish to add effects to the audio already present or being actively added by another Embellish. Send the OUTs to a chorus or distortion or ??? module, and then send the result to the INs.
* An Embellish that is running but has no signal entering the INs will erase the Memory it is running over.
* You can use the Position SET or ADJUST to move the recording head to elsewhere on the Memory. This allows for techniques of "painting" the Memory over time, building up an audio loop.
### Controls

#### BOUNCE Button
When unlit, when the head hits the edge of Memory, it will loop around to the other edge and continue.
When lit, the head will "bounce" off the edges of Memory, which will result in it recording in reverse even though REV is off.
#### REV Button
Unlike Ruminate, Embellish runs only at one speed, but can operate in forward and reverse.
#### Position ADJUST Slider
ADJUST is a self-centering slider that allows you to manually move the recording head within the memory. Note that recording will stop until the ADJUST slider is released.
#### Position SET Input
SET is an input that resets the position of the head. It takes values from 0.0V to just under 10.0V. When the input value changes, recording (if happening) will stop, the head will move to the new position, and then recording will continue.
#### Position INITIAL Knob
A value from 0.0V to 10.0V that sets the position of the head ONLY the first time it is turned on.

If there are multiple Embellishes in an ensemble, it is useful to set this value to something different for each Embellish, so that when the patch is restarted, both heads aren't writing to the same exact position, with results that are unlikely to be intended. Similarly, if a Ruminate is running right alongside an Embellish at the same speed (i.e., "1"), the Ruminate can be ducked to zero volume (see [Click Avoidance](#click-avoidance) below for why); setting their Initial positions differently avoids that problem.
#### Position CURRENT Output
This is a two-channel output indicating the current position of the play/record head:
* The first channel is the position from 0.0V to 10.0V. This can be useful as an input [phasor](https://github.com/mhetrick/hetrickcv/blob/master/docs/Topics/Phasors.md) which [some modules](https://library.vcvrack.com/?query=phasor&brand=HetrickCV&tag=&license=) can use to great effect for controlling other Ruminate and Fixation play heads.
* The second channel is the position in seconds from the start. This can be turned off via a menu option.

Below this is a display showing this position in either:
* seconds.hundredths - if the Memory size is less than 60 seconds OR
* minutes:seconds - if the Memory size is at least 60 seconds
#### RECORD Gate Input and Button
Embellish will record audio if either the button has been pressed into the Recording position or while a gate is being received by the RECORD input.
#### OUT (Left and Right)
To facilitate sound-on-sound techniques and other techniques of manipulation, there are OUT (Left and Right) outputs, which can be routed to any processing you desire and then routed back to the IN inputs.
When attached to a MemoryCV, these can be polyphonic.
#### IN (Left and Right)
While running, the Embellish module writes whatever signal is arriving in the IN (Left and Right) inputs to the Memory. If no signal is present or the cables are disconnected, it will zero out where it is writing to.
When attached to a MemoryCV, these can be polyphonic.

### Menu Options

#### Zero the outputs when not playing
Defaults to true. If true, then when RECORD stops, the L and R OUT ports will drop to 0.0V; if false, then the outputs will remain at the values they stopped at.

#### Have 2nd channel of seconds on CURRENT
Defaults to true. If true, then the second channel is the position in seconds from the start.

### Bypass Behavior
If Bypass is enabled, Embellish will stop writing. However, turning Embellish on and off using Bypass while recording will also bypass the module's Click Avoidance behavior, so it's not generally advised; it will almost surely add clicks to the recording.

# Ruminate
Ruminate, like Fixation, is used to play back audio from a Memory. Ruminate represents a playback head that can be moved freely over the length of the audio buffer.

More than one Ruminate can be used in the same ensemble. On a Depict, each Ruminate will appear as a
line connected to the left edge of the Depict screen.

### Video Demos
* [Fade on Move menu option](https://www.youtube.com/watch?v=dOsupn0-Mxw)
* [V/Oct SPEED menu option](https://www.youtube.com/watch?v=kGKmS2WjqIs)

There are *many* more videos for these modules listed at [the top of this manual](#the-memory-modules-for-vcv-rack).

### Uses
* To listen to audio recorded into the Memory, attach the OUT (Left and Right) outputs to a mixer. Or better yet, put a few Ruminates in different locations and/or different speeds and mix them together.
* Try playing the same audio at different speeds an octave apart. I find that making one Ruminate run at SPEED 1 and others run at, say, 2.0 or 0.5 or .25 works as a nice starting place.
### Controls

#### Position ADJUST Slider
ADJUST is a self-centering slider that allows you to manually move the playback head within the memory. Note that audio output and head movement will stop until the ADJUST slider is released.
#### Position SET Input
SET is an input that resets the position of the head. It takes values from 0.0V to just under 10.0V. When the input value changes, playback (if happening) will stop, the head will move to the new position, and then playback will continue.
#### Position INITIAL Knob
A value from 0.0V to 10.0V that sets the position of the head ONLY the first time it is turned on.

If there are multiple Ruminates in an ensemble and they are moving at the same speed, it is useful to set this value to something different for each Ruminate, so that when the patch is restarted, both heads aren't playing from the same exact position. Similarly, if a Ruminate is running right alongside an Embellish at the same speed (i.e., "1"), the Ruminate can be ducked to zero volume (see [Click Avoidance](#click-avoidance) below for why); setting their Initial positions differently avoids that problem.
#### Position CURRENT Output
This is a two-channel output indicating the current position of the play head:
* The first channel is the position from 0.0V to 10.0V. This can be useful as an input [phasor](https://github.com/mhetrick/hetrickcv/blob/master/docs/Topics/Phasors.md) which [some modules](https://library.vcvrack.com/?query=phasor&brand=HetrickCV&tag=&license=) can use to great effect for controlling other Ruminate and Fixation play heads.
* The second channel is the position in seconds from the start. This can be turned off via a menu option.

Below this is a display showing this position in either:
* seconds.hundredths - if the Memory size is less than 60 seconds OR
* minutes:seconds - if the Memory size is at least 60 seconds
#### PLAY Input and Button
Ruminate will play back audio if either the button has been pressed into the Playing position or while a positive gate is being received by the PLAY input.
#### SPEED Input and Knob
The speed that the playback head is traveling is the *sum* of the SPEED Input and Knob value. If you want the SPEED Input to completely control the speed, set the Knob value to zero.

As you might expect, playback speed will affect the pitch and tempo of the sounds played (the following assumes that the "Use Speed as V/Oct" menu option is unchecked):
* "1" is playback at the speed it was recorded at.
* "-1" is playback in reverse, although note that if the menu option **Behavior at ends** is set to **Bounce**, then when a Ruminate hits the beginning of the audio, it will start playing forwards.
* "0.5" is half speed, pitching the audio down an octave and taking twice as long to play. This is quite possibly the best speed :)
* "2" is double speed, pitched an octave up.

If the "Use Speed as V/Oct" menu option is checked, then the sum of the SPEED input and knob are treated like a V/Oct signal, as seen in
many other modules. More precisely, when SPEED input + knob == 1, then Ruminate will play back at the speed it was recorded at.

The knob goes from -10V to 10V.
#### OUT (Left and Right)
If Ruminate is playing, the audio or CV output is emitted here. When attached to a MemoryCV, these can be polyphonic.

### Menu Options
#### Fade on Move
Affects the behavior when the slider or SET moves the position of the head.
If checked (the default), the L&R outputs will be silent until the position stops changing. If not checked, then the playback will continue as it's being moved.
See [example video](https://www.youtube.com/watch?v=dOsupn0-Mxw).
#### Zero the outputs when not playing
Defaults to true. If true, then when playback stops, the L and R OUT ports will drop to 0.0V; if false, then the outputs will remain at the values they stopped at.
#### Use Speed as V/Oct
Affects how the SPEED is interpreted. When unchecked (the default),
the sum of the SPEED input and control is how many samples the playhead moves forward per sample emitted, so 1 is normal speed, .5 is half-speed. When checked, this sum will be interpreted the way that V/Oct is interpreted in most modules. See [example video](https://www.youtube.com/watch?v=kGKmS2WjqIs).
#### Default direction is reverse
When set, the play head will start by playing in reverse (i.e., from top to bottom). This allows one to use Speed as V/Oct and still play the sample in reverse.
#### Have 2nd channel of seconds on CURRENT
Defaults to true. If true, then the second channel is the position in seconds from the start.
#### Behavior at ends
This is a sub-menu with three options, which determine what Ruminate will do when the playhead hits the top or bottom of memory:
* **Loop Around** - Continue playing at the other end of Memory in the same direction.
* **Bounce** - Continue playing from the same point, but in the opposite direction.
* **Stop** - Ruminate stops playing.
### Randomize Behavior
To make the likelihood of pleasing combinations higher, when the Randomize function on the module menu is chosen, the Speed Knob will be
set to values of a just intonation [diatonic scale](https://en.m.wikipedia.org/wiki/Just_intonation#Diatonic_scale), where "1V" is the root. Best when
the audio content is a fairly consistent single tone.

### Bypass Behavior
If Bypass is enabled, Ruminate will stop playing. However, turning Ruminate on and off by using Bypass while playing will also bypass the module's [Click Avoidance](#click-avoidance) behavior, so it's not generally advised; it will almost surely have clicks in the audio it sends out.

# Fixation
Fixation, like Ruminate, is used to play back audio from a Memory. Fixation has abilities that let it excel at playing short bits of a Memory repeatedly. It's ideal for looping for set lengths of time or for restarting based on a clock signal.

More than one Fixation can be used in the same ensemble. On a Depict, each Fixation will appear as a
short line, not connected to either edge.

### Video Demos
* [Playing sections of Memory](https://www.youtube.com/watch?v=nDcjS6hz9qE)
* [Fixation as Highly Controllable Granular Synth](https://www.youtube.com/watch?v=jzkOs-odrig)
* [Playing Melodies with Short Samples](https://www.youtube.com/watch?v=rDCgencIVIY)

There are *many* more videos for these modules listed at [the top of this manual](#the-memory-modules-for-vcv-rack).

NOTE: These videos were made while Fixation was being developed, and so the module will look different from how it does now.

### Controls

The STYLE control is key to understanding how Fixation will behave. Note that some controls will have no effect if particular STYLEs are selected.

#### CLOCK Input

Three of the STYLEs initiate and restart playback by triggers received at this input.

#### POSITION Knob, Attenuverter, and Input

When a position to play from is needed (see the STYLE section below), the value of the POSITION Input (if present) is multiplied by the Attenuverter value, and this product is added to the value of the POSITION knob. That value is wrapped around into a value from 0V-10V, and that position within the buffer will be used.

#### LENGTH Knob, Attenuverter, and Input

When a length of audio to play is needed (see the STYLE section below), there are two ways this might be determined:
* (default) the value of the LENGTH Input (if present) is multiplied by the Attenuverter value, and this product is added to the value of the LENGTH knob. That value is limited to a value from 1 ms to 10 seconds, and that length of audio within the buffer will be played.
* if the **Interpret LENGTH as tempo and note length** menu option is set, then the input acts like a clock measuring the tempo of triggers to it, and the knob now selects from a variety of note lengths (e.g., quarter note, dotted 1/8th, etc.) based on that tempo.

#### COUNT Knob

The third STYLE uses this count from 1 - 128 to determine how many repetitions to play (at most) for each CLOCK input.

#### STYLE Knob
There are four possible settings for STYLE:
* **CLOCK Restarts: Starts when CLOCK goes high (LENGTH and COUNT ignored)**
* Every time a trigger is received by the CLOCK input:
* * playback quickly fades out and stops (if already in progress)
* * the playhead moves to POSITION
* * a trigger is output at TRIG
* * the playback quickly fades up and plays until the next CLOCK.
* **Always plays LENGTH: (CLOCK and COUNT ignored)**:
* Playback starts at POSITION for LENGTH milliseconds; LENGTH is read every time the loop restarts. Once that playback is complete:
* * playback quickly fades out and stops (if already in progress)
* * the playhead moves to POSITION
* * a trigger is output at TRIG
* * the playback quickly fades up and plays until length is reached.
* **CLOCK starts repeats: COUNT repeats of size LENGTH**:
* Every time a trigger is received by the CLOCK input:
* * the LENGTH is read, and a repeat counter is set to zero.
* * the playhead moves to POSITION
* * a trigger is output at TRIG
* * playback quickly fades up and plays for LENGTH milliseconds.
* * the counter is incremented by one. If that counter is now greater than or equal to COUNT, then
playback stops, otherwise we move to POSITION and play again for LENGTH (which is reread) milliseconds.
* **CLOCK as Gate: Plays only while CLOCK is high (LENGTH and COUNT ignored)**
* CLOCK is treated like a Gate:
* * playback quickly fades out and stops (if already in progress)
* * the playhead moves to POSITION
* * a trigger is output at TRIG
* * While CLOCK is high, Fixation will play.
* * When CLOCK goes low, Fixation stops playing.

#### Position CURRENT Output
This is a two-channel output indicating the current position of the play head:
* The first channel is the position from 0.0V to 10.0V. This can be useful as an input [phasor](https://github.com/mhetrick/hetrickcv/blob/master/docs/Topics/Phasors.md) which [some modules](https://library.vcvrack.com/?query=phasor&brand=HetrickCV&tag=&license=) can use to great effect for controlling other Ruminate and Fixation play heads.
* The second channel is the position in seconds from the start. This can be turned off via a menu option.

#### TRIG Output
This will output a short trigger whenever the play head starts playing from a POSITION. This can be useful for starting an envelope around the sound that Fixation outputs.

Note that this will likely NOT be precisely the same as when a CLOCK is received (in STYLEs that use CLOCK), because Fixation will quickly fade down the audio it's currently playing before starting the next playback. See the [Click Avoidance](#click-avoidance) section for more detail.

#### PLAY Input and Button
Fixation will play back audio if either the button has been pressed into the Playing position or while a positive gate is being received by the PLAY input.

The button will be lit only if the playhead is actively playing back audio. For example, in the "CLOCK starts repeats: COUNT repeats of size LENGTH" style, it will be unlit
after COUNT repeats have completed.
#### SPEED Input and Knob
The speed that the playback head is traveling is the *sum* of the SPEED Input and Knob value. If you want the SPEED Input to completely control the speed, set the Knob value to zero.

As you might expect, playback speed will affect the pitch and tempo of the sounds played (the following assumes that the "Use Speed as V/Oct" menu option is unchecked):
* "1" is playback at the speed it was recorded at.
* "-1" is playback in reverse, although note that if the menu option **Behavior at ends** is set to **Bounce**, then when a Fixation hits the beginning of the audio, it will start playing forwards.
* "0.5" is half speed, pitching the audio down an octave and taking twice as long to play. This is quite possibly the best speed :)
* "2" is double speed, pitched an octave up.

If the "Use Speed as V/Oct" menu option is checked, then the sum of the SPEED input and knob are treated like a V/Oct signal, as seen in
many other modules. More precisely, when SPEED input + knob == 1, then Fixation will play back at the speed it was recorded at.

The knob goes from -10V to 10V.
#### OUT (Left and Right)
If Fixation is playing, the audio or CV output is emitted here. When attached to a MemoryCV, these can be polyphonic. 

### Menu Options
#### Use Speed as V/Oct
Affects how the SPEED is interpreted. When unchecked (the default),
the sum of the SPEED input and control is how many samples the playhead moves forward per sample emitted, so 1 is normal speed, .5 is half-speed. When checked, this sum will be interpreted the way that V/Oct is interpreted in most modules. See [example video](https://www.youtube.com/watch?v=kGKmS2WjqIs).
#### Zero the outputs when not playing
Defaults to true. If true, then when playback stops, the L and R OUT ports will drop to 0.0V; if false, then the outputs will remain at the values they stopped at.
#### Interpret LENGTH as tempo and note length
When set, the length controls change their meaning. The attenuverter disappears, the input acts like a clock measuring the tempo of triggers to it, and the knob now selects from a variety of note lengths based on that tempo.
#### Default direction is reverse
When set, the play head will start by playing in reverse (i.e., from top to bottom). This allows one to use Speed as V/Oct and still play the sample in reverse.
#### Have 2nd channel of seconds on CURRENT
Defaults to true. If true, then the second channel is the position in seconds from the start.
#### Behavior at ends
This is a sub-menu with three options, which determine what Fixation will do when the playhead hits the top or bottom of memory:
* **Loop Around** - Continue playing at the other end of Memory in the same direction.
* **Bounce** - Continue playing from the same point, but in the opposite direction.
* **Stop** - Fixation stops playing until the next event that causes it to play occurs.
### Randomize Behavior
To make the likelihood of pleasing combinations higher, when the Randomize function on the module menu is chosen, the Speed Knob will be
set to values of a just intonation [diatonic scale](https://en.m.wikipedia.org/wiki/Just_intonation#Diatonic_scale), where "1V" is the root. Best when
the audio content is a fairly consistent single tone.

### Bypass Behavior
If Bypass is enabled, Fixation will stop playing. However, turning Fixation on and off by using Bypass while playing will also bypass the module's [Click Avoidance](#click-avoidance) behavior, so it's not generally advised; it will almost surely have clicks in the audio it sends out.

![Line Break image](images/Separator.png)

# Differences between Memory and MemoryCV Ensembles

While any Ensemble can use either a Memory or a MemoryCV module on the left side, there are differences in how they behave:

* Sample rate: Memory uses the VCV Rack sample rate at the time it is created. MemoryCV is always 1000 Hz.
* RAM usage and file sizes. Due to the lower sample rate, MemoryCV will use less RAM and write much smaller files.
* The signals saved and played back by a MemoryCV can be polyphonic, with up to 16 channels on both the L and R side. The L and R audio signals that Memory saves and plays back are mono.
* To avoid transients and pops, Memory does smoothing of transitions between recorded sections. MemoryCV does not, as it might lead to undesirable values (like pitches between two values).
* Another way that Memory avoids pops is by ducking the volume of a playback head when passing a recording head. MemoryCV does not do this.
* During playback, if the playback head is between samples (which often happens if playing at speeds other than "1"), then the module has to decide whether or not to create an intermediate value between the two nearest samples (known as "interpolation"). If using a Memory, then this will occur, since audio sounds fine that way. When using a MemoryCV, it does not do interpolation, since intermediate values can be far different from the intent (e.g., intermediate V/Oct values would introduce new notes.)

For more detail, see the [Click Avoidance](#click-avoidance) section. Ensembles with a Memory do the Click Avoidance steps, because the data in the Memory is presumed to be audio. Ensembles with a MemoryCV do not do Click Avoidance techniques, because the data is presumed to NOT be audio, and introducing intermediate smoothed values is unlikely to be the intent.

# CSV Files
Both Memory and MemoryCV can save and load Comma Separated Value (CSV) files as well as WAV files. CSV files are very simple text files with two or more numeric values separated by commas. Many programs can produce CSV files, including most spreadsheet software, programming languages, and even simple text editors like Windows Notepad.

## CSV Format
Lines in a monophonic (just L and R) CSV file can look like any of these lines:
```
1, 0
2.2218  ,-8.71234
-10, 2.2
```

The first value is the left signal, the second is the right signal. Any line that isn't of the form:
```
[number],[number]
```

will be ignored. 

Lines in a polyphonic CSV file can have up to 32 numbers separated by commas. See the section just below for how the header line on a CSV affects how the columns are interpreted.

CSV files must end with ".csv" to be recognized as such.

## Polyphonic CSV
Both Left and Right can have as many as 16 channels.

If there is more than one channel per L or R, the resulting CSV should have a header line to inform the reader of that. E.g., 

```
"L1,L2,R1,R2" -> two left and two right channels
"L1,L2,L3,L4,R1" -> four left channels and one right channel
```

Files written by MemoryCV will include such header lines. If there is only one Left and Right channel, the header is unnecessary.

## Uses
Typically one would not save/edit/load CSV files in the audio-focused Memory module, as audio data is very voluminous and there are easier ways to make small edits to audio files (e.g., Audacity). And of course, there are infinitely many ways to create control voltage signals within VCV Rack, so I won't suggest this is the *best* way to manipulate control voltage. But for **precisely** describing Control Voltage values with **millisecond accuracy**, a CSV file loaded into **MemoryCV** is quite useful (albeit verbose to create manually). If you've longed to control your music with the help of a spreadsheet, here is your chance!

More realistically, one can also record control voltage into a MemoryCV, save it as a CSV file, then fine tune the values and timing within the CSV file, and load the file and use it within MemoryCV.

## CSV file and Sample Rate
Unlike WAV files, CSV files have no inherent notion of sample rate, meaning that loading a CSV file into a MemoryCV is treated at the sample rate of MemoryCV (1000 lines per second). In the case of a Memory, it would be loaded at the sample rate that VCV Rack is running at (e.g., 48000 lines per second).

For a MemoryCV, if you wanted, say, a quarter of a second of (1.123, 10), then in the file that would be 250 lines of:
```
1.123, 10
...
```
Again, a spreadsheet's copy and paste (and line counting) ability is useful here.

Alternatively, you could make shorter files, and then play them with Ruminate or Fixation at slower speeds than "1". For example, if you make a four line CSV file, load it into MemoryCV, and set the play speed of Ruminate to 4/1000 = 1/250 = 0.004, then Ruminate will take a second to play all four values. 

# Click Avoidance
Having recording heads starting and stopping and playback heads moving past recording heads is a recipe for usually annoying clicks and pops. A math-oriented person (like myself) might think of them as "discontinuities". For the sake of brevity, I'll forego describing all of the ways that the Memory system works to avoid these, and just mention a couple things:
* A playback head (i.e., Ruminate or Fixation) will fade its output volume to zero when it passes over a recording head, and then fade the volume back up. This usually happens in less than a millisecond of time, and is, in my experience, not noticeable. However, a side effect of this is that if a playback head is moving at the same speed as a recording head and very closely near it (like within 50 samples), its volume may be reduced or even zero. Setting the INITIAL position knobs to different values can help spread them apart when you start up the patch.
* Similarly, when two recording heads pass each other (e.g., in opposite directions), they will both fade out the signal they are writing to Memory.
* Another source of clicks is turning the playback head on and off, so this also fades in and out.
* Whenever a recording head starts or stops, it will "smooth out" where that happened.

Again, all of these interventions are quite brief in duration and you can safely forget they are happening; I'm just mentioning it here for completeness.

### Related Modules
Any Delay or Sampler module can do some of what the Memory system can do.

![Line Break image](images/Separator.png)

# Acknowledgements
Many thanks to [Marc Weidenbaum](https://disquiet.com/) for his offhand suggestion to me
that resulted in this idea coming to fruition. His encouragement and enthusiasm for
this idea was essential to it reaching this point.

Thanks to both [BaconPaul](https://baconpaul.org/) and
[pachde](https://library.vcvrack.com/?query=&brand=pachde&tag=&license=) of the VCV Rack
community for greatly extending my silly idea to send text over a VCV cable and
seeing far more value in it than I did. And for then doing the actual work of
implementing it.

Thanks to [Omri Cohen](https://www.youtube.com/@OmriCohen-Music) for making videos explaining these modules
that far surpass my ability to do so.

And my deepest gratitude to Diane LeVan, for letting me ignore her and actually useful household projects
for periods of time just to create these things. I apologize for
waking up with new ideas at 5AM, and for having a retirement hobby that
is nearly impossible to even *start* describing to any of our friends.
