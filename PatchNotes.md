# Enhanced SCCT Patch Notes

### Gameplay
- Added a new difficulty called Elite, which removes starting ammo and disables manual saves. The game can only be saved once at each Medkit location.
- Added an option to randomize lockpick combinations. In Coop, the host's setting is used.
- Added an option to unlock all levels.
- Added an option to show/hide the HUD, along with an optional keybind to toggle it during gameplay.
- Added an option to hide the goggle borders.
- Added an option to use the Xbox Coop HUD, which displays your teammate's name and health in the lower-left corner of the screen.
- Adjusted the Communication Box to align with the left side of the screen, matching other HUD elements such as the Timer.
- Improved the Optic Cable's crouch transition when used while standing.
- Fixed a bug where Coop actions could be started while the OPSAT was open.
- Fixed a bug in Coop where a player knocked out while using a keypad could continue walking around as a ghost.
- Fixed a bug where the HUD remained visible while lockpicking, which is now hidden to match the Xbox version.
- Fixed a bug where lights with a heat radius would not count toward the shadow meter while using Thermal or EMF Vision, if the player was inside the light's radius but outside its heat radius.
- Fixed a bug where turning off a vision mode that was turned on while using the EEV would play the wrong sound.
- Fixed several AI bugs at high frame rates that would break their pathing, cause them to walk into objects or shuffle in place, or make their heads twitch.
- Fixed a bug where some fast-moving objects could collide with nearby objects at high frame rates and return to their original position.
- Fixed a bug where security cameras, turrets, and tanks would patrol at uneven speeds at high frame rates, causing their rotation sound to repeatedly restart.
- Night Vision, Thermal Vision, and EMF Vision noise now play at their original speed instead of running faster at high frame rates.
- EMF Vision's distortion effect now plays at its original speed instead of running faster at high frame rates.

### Input
- Added an option for normalized movement, preventing diagonal input from increasing movement speed. In Coop, the host's setting is used.
- Improved controller support to more closely match the Xbox version. Controller support uses SDL3, so a wide range of controllers are supported, including PlayStation controllers.
  - Some limitations remain while playing Coop, such as not being able to use the Xbox's quick inventory.
- Added full controller support in PC menus, which have been overhauled to be navigated entirely on a controller without needing a keyboard.
- Added controller button prompts in the menus and HUD.
- Added vibration support for controllers.
- Added an option to adjust controller sensitivity.
- Added an option to allow background input for controllers, so the game can still be controlled while the window is unfocused.
- Mouse input has been corrected to accurately read data at high polling rates, eliminating the need for 125 Hz polling rate.

### Graphics
- Added widescreen support. All resolutions are now displayed in-game, the FOV is automatically adjusted by aspect ratio, and the HUD is offset to the screen edges.
- Added an option to use widescreen menus, which extend the menus and loading screens to the screen edges.
- Added an option to choose between Fullscreen, Windowed, and Borderless in the Display settings.
- Added an option to adjust the FPS Limit in the Display settings.
- Added an option to use SMAA anti-aliasing.
- Removed the restriction that prevented MSAA from being used while HDR Rendering was enabled.
- Added three new higher shadow resolution options: Very High (4K), Ultra (8K), and Maximum (16K).
- Added an option to increase the Shadow Distance by up to 8x.
- Glow effects, such as Thermal Vision, are now rendered at a resolution scaled to the display resolution, preventing them from looking low resolution at higher resolutions.
- Fixed a graphical bug that occurred while using Night Vision with MSAA enabled.
- Fixed a rendering bug where glass in front of glowing surfaces would bloom into a bright white glare with HDR Rendering enabled.
- Fixed crashes that could occur when alt-tabbing out of the game in Fullscreen, particularly when an overlay such as RivaTuner was hooked.

### Networking
- Added Steamworks support, allowing you to join friends directly through Steam by using invites or selecting Join Game on their profile.
- LAN Sessions now have the functionality to connect over the internet via IP address.
  - The Filter button in the LAN Games List has been replaced with IP Join, which allows you to connect directly to a host's IP address.
  - UPnP (Universal Plug and Play) will automatically port forward when hosting a game session if enabled in your router.
  - Port numbers can be configured by editing `GamePort` and `VoicePort` in `EnhancedSCCT.ini`.
- The host can now adjust the Coop tick rate, which was capped at 35 Hz in the original game, up to 127 Hz.
- The host can now adjust the Coop input delay, lowering the minimum from the original 50 ms down to 0 ms.
- The host can now create a manual save with their teammate and resume it in a future session, a feature from the Xbox version that was never included on PC.
- Loading screens in Coop now require a keypress from both players to begin, giving both players time to read the loading screen.
- Improved stability for Coop disconnections that could occur when launching a mission.

### Voice Chat
- Voice Chat has been completely rewritten to no longer use Microsoft DirectPlay, as it is no longer compatible with modern versions of Windows.
- Significantly improved Voice Chat quality by switching to the latest version of the Opus Codec.
- Added an option to use the Whistle key for Push-to-Talk.
- Added an option to select which recording device to use as your microphone, instead of only being able to use the Windows default.

### Miscellaneous
- Added an "Enhanced" tab in the Settings menu for configuring Enhanced settings.
- Difficulty is now displayed on the Mission Statistics page upon completing a mission.
- Save games now display a snapshot of where you saved on the Load Game page, similar to the Xbox version.
- Save games now use a new file extension for Enhanced to prevent incompatible saves from the original game from being displayed.
- Added an option to play loading screen videos, which were originally featured in the Xbox version.
- Added an option to skip intros.
- Added an option to restore the in-game console.
- Added an option to open multiple instances of the game.
- The Steam overlay is now automatically enabled. Previously, the game was blacklisted from using the Steam overlay.
- Localization fixes, including typo corrections and consistency improvements.
- [DSOAL](<https://github.com/kcat/dsoal>) is included to optionally restore EAX support.

### Editor
- Added custom map support. Custom maps are automatically added to the end of the mission list.
- Added the option to fully extract `dynamic-pc.umd`, allowing the game to run entirely on loose files. This is highly recommended when using UnrealEd to browse the game's files on disk.
- The game can now run on loose files. Files placed in the game directory are loaded first, before falling back to `dynamic-pc.umd`.
- Includes UnrealEd, which allows you to create custom maps or edit any of the game's content.
- Includes a UCC compiler, which allows you to compile UnrealScript for the game.
- Includes [reDARE](https://github.com/Joshhhuaaa/reDARE), a sound editor for Splinter Cell's DARE audio engine that allows you to browse, play, extract, and rebuild the game's sound banks.

### Maps
- Bathhouse
  - Restored the level's own fight music, which the original game replaced with the fight music from Kokubo Sosho.
- Seoul 3
  - Fixed a bug that prevented the level from being completed with a 100% success rating.
  - Disabled alarms, similar to the Seoul levels in single player, as alarms being triggered in this level was unintended.