# LEGO Island Xtreme Stunts Recompiled 0.1.1-alpha

An unofficial native Linux version of LEGO Island Xtreme Stunts (2002, PC). It contains nothing of the
game: setup reads your own copy, translates the game's program into C on your computer and builds it
there.

**This is an early alpha, and hardly anyone has played it.** Almost everything below was checked by
automatic test runs, which play the start of the game and the start of each
other level. As far as we know, nobody has played it from start to finish. Please report what breaks.

## New in 0.1.1-alpha
Both of these came from the first player's report. Thank you!
- The car race has its city back: buildings, street lamps, palm trees and the beach were all left out.
- The game no longer closes after the first award. The director's film now plays on the studio's screen.

## What you need
- Your own copy of the PC game, **the 2005 rerelease disc (Europe: English, German, Spanish, Italian)**:
  the disc, an image of it (.iso), or a folder with the disc's files. Setup checks every file and says so
  if it is another version. The first 2002 release has a different program and doesn't work yet.
- A 64-bit Linux from 2024 or later (glibc 2.38 or newer, such as Ubuntu 24.04 or Fedora 39).
- A graphics card and Vulkan driver that DXVK can use.
- About 1 GB of free space while it sets up. About 600 MB of that stays.

Setup takes about a minute on a fast PC, longer on a slow one, and needs no internet.

## Setting it up
Download the AppImage, make it executable (in the file's properties, or `chmod +x`) and open it. The first
time, show it your copy of the game: it checks the files, copies them and builds the game, once. After that
it starts the game.

## What works in the test runs
- The main menu, starting a new game, the intro, the first stunt and arriving on the island after it.
- The start of every other level, which the tests started directly rather than by playing up to it: the
  car, jet-ski, plane, bike and parachute stunts, the puzzles, the warehouse and the post office, and the
  Brickster's tower.
- The award scene, the director's film after it, and going on from there.
- Music and sound.
- Widescreen at your screen's own size, with the menus and other flat pictures kept in their 4:3 shape.
- A steady 60 frames a second. Faster rates upset the original: at very high ones the jet-ski race goes white.
- The keyboard, or an Xbox-style controller, plugged in at any time.

## What doesn't work, or not fully
- The new settings (widescreen, full screen or window, frame limit) aren't in the game's menus yet: they
  are in the file `options.txt`.
- The game's on-screen help names keys, not controller buttons.

## What nobody has tried
- Speech, checked by ear.
- Finishing the other stunts, and everything later in the story. The films at the pizza house.
- Saving a game and loading it again. Don't count on a save yet.
- The closing film.
- Turning the camera with a controller, which didn't seem to work in one test run.
- Playing in German, Spanish or Italian.

## Good to know
- This version doesn't need the disc after setup.
- Everything is kept in `~/.local/share/lixs-native`: the copied game, saves, settings and `setup.log`.
  If setup or the game fails, please attach `setup.log` or `last-run.log` to your report.
- LEGO and LEGO Island are trademarks of the LEGO Group. This project is not made, endorsed or supported
  by the LEGO Group or Silicon Dreams.
