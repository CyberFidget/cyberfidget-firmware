# Changelog

All notable changes to Cyber Fidget firmware are recorded here.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project uses [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

**How this file is used.** The release workflow lifts the `[Unreleased]`
section verbatim into the top of the GitHub release notes, then appends the
full commit list below it. So this section is the short, human-written
"what changed for you" summary, and the commit list is the detail.

**Who writes it.** Whoever lands a change adds a line here in the same pull
request. Write for someone holding the device, not for someone reading the
code -- name what the change does, not how it is built. The release manager
tidies the section when cutting the release; the workflow stamps the heading
with the version and date automatically.

## [Unreleased]

### Added

### Changed

### Fixed

### Removed

## [1.7.3] - 2026-12-22

### Added

### Changed

### Fixed

- Back no longer gets stuck inside a menu list after an app is installed while you are in that list or in an app opened from it.

### Removed

## [1.7.2] - 2026-11-22

### Added

### Changed

- Self Test runs the checks that need nobody first: the charger, the battery and the speaker. The speaker tone tells you it's ready for you. The screen then shows "Press any button to start" and waits with no time limit. Press any button and it starts the hands-on checks: the buttons, the slider, the accelerometer, the screen patterns and the LEDs. You no longer have to be there when it starts, and a step no longer times out because you were away.
- If a button is stuck down when you start, the buttons check begins after 15 seconds anyway, and the stuck button is marked as a problem.
- Self Test started from the menu still lets the Fidget fall asleep if you leave it waiting. Started from the USB serial console, it stays awake while it waits.
- USB serial console: `health status` reports `state=ready` while Self Test waits for a press, and the step list shows a `ready` line when the wait begins. `health report` keeps the same step order as before.

### Fixed

### Removed

## [1.7.1] - 2026-11-21

### Added

- New app, Tools > Self Test: checks the charger, buttons, slider,
  accelerometer, speaker and microphone by itself, and walks you through
  the screen patterns and the LEDs (a color cycle, then all off) with
  Enter for "looks right" and Back for "problem". The sound step always
  runs at the same volume, whatever another app left it at. The last
  result is kept on the Fidget, and each step can be followed and answered
  over USB with the new `health` serial commands.
- The website can now read and change the usage-sharing setting over USB,
  and change it for a linked Fidget at its next check-in. A change made on
  the Fidget wins over an older request from the website, and turning
  sharing off from either side always applies.

### Changed

- Settings > Updates > "Share battery data" is now called "Share usage
  data", the same name the website uses. Your choice is kept.
- Music Player restarts the Fidget into itself ("Restarting for
  Bluetooth...") whenever Bluetooth would not have enough memory to
  connect, not only after WiFi was used. It then opens straight back in
  Music Player.

### Fixed

- Connecting to Bluetooth headphones or speakers in Music Player no longer
  restarts the Fidget to the menu, which happened most often on a Fidget
  with many apps installed.
- Switching Music Player's output from the speaker to Bluetooth no longer
  restarts the Fidget to the menu: it restarts into Music Player and
  connects to the device you picked.
- Leaving Music Player after playing through the speaker no longer
  restarts the Fidget.
- Music Player finds every song in the `media` folder, including songs
  copied onto the card with a card reader; resume picks up the right song
  and position, and opens the Library if that song is gone; the LED Sync
  setting is remembered.
- A stored app list that can't be read is now reported as damaged instead
  of as missing, so the website won't overwrite it with the built-in menu.
  Saving the app list is safe against a power cut at any moment.

### Removed

## [1.7.0] - 2026-11-08

### Added

- New app, Tools > Counter: two tallies side by side. The left buttons add
  to the left count and the right buttons to the right one; hold the top
  button on a side to zero it. Counts are kept when the Fidget is off.
- Counter and Home Remote pick up where you left off: if the Fidget falls
  asleep while one of them is open, waking it opens that app again. Back
  takes you to the menu as usual. Switching off with Power Manager, or any
  other restart, still starts at the menu.
- In Dev mode, when you send a firmware update from the website while
  Counter or Home Remote is open, the Fidget opens that app again once the
  new firmware has started. If the update doesn't go through, it starts at
  the menu. This works from the first update after 1.7.0 is installed.

### Changed

### Fixed

- The button press that wakes the Fidget only wakes it. Holding it down
  while the Fidget starts no longer counts as a press in the app or menu.
- Deleting a playlist in the Web Portal works. It could fail before, or
  overwrite the playlist instead of deleting it.
- The `wifi add` command in the USB serial console turns down a network
  name or password that contains a line break and says why, instead of
  saving a cut-off one.

### Removed

## [1.6.0] - 2026-10-21

### Added

- New app, Tools > Home Remote: control the lights and speakers in your Home
  Assistant from the Fidget. Favorites lists the lights, speakers, scenes and
  scripts you give the `cyber_fidget` label in Home Assistant, and Rooms lists
  your Home Assistant areas. Hold Enter on a row to switch a light on or off,
  play or pause a speaker, or run a scene or script without opening it.
- In Home Remote, a light's screen turns it on or off, sets the brightness
  with the slider, adjusts red, green and blue, and picks a colour or an
  effect when the light has them. Opening a light changes nothing until you
  move the slider past its current level.
- A speaker's screen plays and pauses, sets the volume with the slider, skips
  tracks and mutes, where the speaker supports it, and shows what is playing.
- Home Remote can show a light's colour on the front LEDs. Turn it off with
  "Mirror on LEDs" on Home Remote's Status screen.
- Set up Home Remote from your phone: the Web Portal's Settings > Network has
  a Home Remote card for your Home Assistant address and access key, with a
  Test connection button and steps for making an access key in Home
  Assistant. You need Home Assistant on your home Wi-Fi.
- Apps you make can check a button press right inside `update()`:
  `buttonManager.wasPressed(...)` and `wasReleased(...)` are true once per
  press, with no callback needed.
- Apps you make can read the slider as a whole number that rises as you slide
  up: `sliderPercent()` (0 to 100), `slider255()` and `slider4095()`.
- Apps you make can set one LED with `setLed(index, r, g, b, w)`.

### Changed

- Typing an unknown command into the USB serial console no longer repeats
  what you typed back, so a pasted access key can't show up in the console.

### Fixed

- `sliderPosition_12Bits_Inverted_Filtered` now reads the slider on the
  device and in the emulator. It always read 0 before.

## [1.5.0] - 2026-10-07

### Added

- Several sounds can now play at once. Booper plays one note per held button,
  tuned so any buttons held together make a chord.
- Booper's bottom-right button switches between chord sets: Major, Minor,
  Power, Sus4 and Pentatonic.
- Settings > Sound > Speaker EQ lets you choose how the speaker sounds:
  Balanced, Loud or Off. Your choice is kept through sleep and power-off.
- Apps you make in the App Builder can now play several notes at once and read
  how loud the microphone hears.
- Apps you make can now tell how long a button was held and whether a button
  is down right now.
- Apps you make can use more of standard C++: `<functional>`, `<vector>` and
  `<algorithm>`.
- Settings > Updates has an "About this Fidget" page showing the firmware
  version, build, type, build date and board revision. The Status screen shows
  the firmware version too.
- Check for updates now shows each step as it happens (joining Wi-Fi, checking
  in, looking for updates, getting apps), with a timer and a plain reason if
  something fails.

### Changed

- All sounds now come from a new audio engine. Tones are cleaner, low notes
  are easier to hear on the small speaker, and sounds start and stop without
  clicks.
- The speaker is tuned for how the Cyber Fidget's case shapes its sound, so
  everyday sounds come through louder and clearer.
- An app that needs newer firmware now says so on screen and returns to the
  menu, instead of stopping partway through when it reaches something your
  Fidget can't do yet.
- In the App Builder's emulator, sounds now play exactly as they do on the
  device.

### Fixed

- Short beeps now last as long as asked. They used to run two to three times
  longer.
- Saving the battery history no longer interrupts a sound that is playing.
- The App Builder's emulator now draws exactly like the device, and adding a
  number to text works as it does on the device.

### Removed

## [1.4.1] - 2026-10-03

### Added

- Drawings and animations sent to the device can now play from the Screensavers
  menu.
- Wi-Fi networks can be found, saved, and tested over USB, without opening the
  Web Portal.
- The device can now report its built-in menu over USB, even when no custom
  menu has been saved.

### Changed

- The phone companion now tells incomplete memory card copies, device
  connection problems, and speech download failures apart, with advice for each.

### Fixed

- Menu changes now keep nested categories and leave apps that were not part of
  the change in place.
- Reordering the menu on the device now saves the new order for the next start.
- The battery bar screen now clears the lights when it opens and closes.
- Phone companion buttons now respond while waiting for device status. A late
  reply no longer resets the page you are using or clears work in progress.
- Creating a daily note without a saved provider key now opens the correct
  transcription settings.
- Notes checkboxes now work with the keyboard and screen readers, and Select
  All shows when only some notes are selected.
- Speech downloads now catch badly cut-off files before saving them, and
  transcription can be retried after a failed setup instead of staying stuck.
- Live captions now warn when speech repeatedly returns no text, with advice
  to replace a damaged speech pack.
- Stopping live captions now cancels a start that is still waiting. Text from
  a stopped run is no longer shown, sent to the device, or saved in a later run.

### Removed

## [1.4.0] - 2026-09-30

### Added

- Battery protection: the device now powers down safely before the battery
  drops to a level that would damage it.
- An always-on battery diary that records run time and charge behavior, plus
  an opt-in soak mode for long unattended tests.
- Live captions on the phone companion now show latency badges, a "falling
  behind" indicator, and a timing summary at the end of a session.
- A Timers app, and a new mode in the Particle sim.
- Ragdoll Fidgie, a physics demo app.
- 3D wireframe models and posable jointed characters are now available to app
  authors.
- The phone companion now ships ready to copy with every release, so you no
  longer have to build it yourself.
- Files can be listed, inspected, and pulled off the device over USB.
- The menu wraps around: pressing Up on the first item jumps to the last, and
  Down on the last jumps back to the first.

### Changed

- The Web Portal and the phone companion now read as one app instead of two
  separate sites, on the new design language, with one shared navigation
  across both device surfaces.
- Live captions default to a faster speech model, and model settings are split
  out so transcription and live captions can be set independently.
- Portal pages are served compressed, reclaiming about 64 KB of app space, and
  about 28 KB of memory was recovered for the portal.
- Custom apps run on their own on-demand task and can now use the graphics
  runtime, including shapes, progress bars, and wrapped text.
- Dino Run and Spaceship now draw from the shared asset pipeline.
- Entering the Web Portal is now a session: it confirms before exiting and
  restarts cleanly on the way out.

### Fixed

- The emulator now draws lines pixel-for-pixel the same as the device.
- Memory card access is owned in one place and parked before sleep.
- Bluetooth: the device restarts into the portal when Bluetooth is active, and
  falls back cleanly when the combined-mode release fails.
- The portal now reports a Wi-Fi bring-up failure instead of silently
  swallowing it.
- Device status no longer errors when no memory card is inserted.
- The remove-download button is hidden when there is nothing downloaded.
- Live captions no longer duplicate partial text or lose their place when the
  backlog fills up.
- The menu highlight no longer drifts out of step with the item that opens.
  Navigating quickly could leave the highlight on the wrong row, or open an app
  other than the one that looked selected.

### Removed

- Dead header generation left over in the app module build.

[Unreleased]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.7.3...HEAD
[1.7.3]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.7.2...v1.7.3
[1.7.2]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.7.1...v1.7.2
[1.7.1]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.7.0...v1.7.1
[1.7.0]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.6.0...v1.7.0
[1.6.0]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.5.0...v1.6.0
[1.5.0]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.4.1...v1.5.0
[1.4.1]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.4.0...v1.4.1
[1.4.0]: https://github.com/CyberFidget/cyberfidget-firmware/compare/v1.3.3-rc2...v1.4.0
