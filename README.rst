Wolfenstein 3D
==============

MS-DOS (DJGPP) and Linux (SDL2) ports, with network co-op and
deathmatch.

MS-DOS port (DJGPP)
-------------------

This fork builds the id source as a 32-bit DJGPP (DPMI) program for
MS-DOS / FreeDOS, the same way as
`baremetaldoom's msdos build <https://github.com/jasonbrianhall/baremetaldoom/tree/master/msdos>`_.
File names are lowercase; the source is in ``wolfsrc``.

::

  cd msdos
  make                    # wolf3d.exe with CWSDPMI built in
  make VERSION=wl1        # for the shareware data (default: wl6)
  make run DATA=~/wolf3d  # try it in DOSBox

``VERSION`` picks the data the game is built for: ``wl6`` (1.4 GT /
Activision, as sold on Steam and GOG), ``wl6apo`` (1.4 Apogee),
``wl1`` (1.4 shareware), ``sod`` and ``sdm`` (Spear of Destiny and its
demo, make ``spear.exe``). It uses ``i586-pc-msdosdjgpp-gcc`` if it's on
the PATH, the ``djfdyuruiry/djgpp`` Docker image otherwise.

There's no memory check at startup at all: memory is plain ``malloc``
(a machine without enough gets "Out of memory"), the page file is read
into memory once, and the signon screen's gauges just show full, so the
conventional / EMS / XMS probing and paging are gone and nothing asks
the DPMI host how much memory there is. The assembly (raycaster, compiled scalers,
sound interrupt handlers, decompressors) is C. The hardware is driven as
before: mode X VGA, keyboard and timer interrupts, PC speaker, AdLib,
Sound Blaster (``BLASTER=``) and Sound Source. ``CONFIG`` files are
shared with the original; saved games are not.

``make setup`` builds ``setup.exe`` and ``ipxsetup.exe`` (one program
for every version: it finds the data in the current directory). SETUP
edits the ``CONFIG`` file in blue DOS screens: sound (and the sound
effects and music volumes), keys, mouse, joystick, view size. Its "Single
player game" screen picks the episode, level and skill and starts the game
right there (``wolf3d -episode 2 -level 4 -skill 3`` does the same), and
turns on the debug keys (see Cheats below); it keeps those in
``SINGLE.CFG``. Its Keyboard screen can make the left and right
keys strafe instead of turn ("Left and right: Strafe"), for turning with
the mouse; set those two keys to A and D for the modern layout. Mouse
sensitivity goes up to 20 (the original's 0-9 are as they were; the
original game only knows 0-9, so don't share a CONFIG set higher with it). (It's
kept after id's fields in ``CONFIG``, so the original game still reads
the file; demos don't record it, so the keys turn while one is made.) IPXSETUP opens on the co-op menu (players,
episode, level, skill, friendly fire) and runs the game; with options
(``ipxsetup -nodes 3 -level 2``) it runs it straight away.

Co-op over IPX for 2 to 4 players: every player starts the game with
an IPX driver loaded (DOSBox: ``ipx=true``, then ``IPXNET STARTSERVER``
on one and ``IPXNET CONNECT <address>`` on the others)::

  wolf3d -nodes 2 -episode 1 -level 1 -skill 2

It's lockstep, like Doom: only the controls go over the network, so all
machines run the same game. Player 1's episode, level and skill are
used. A dead player comes back at the level start after three seconds;
keys are shared (and show on everyone's status bar). Players block each other like actors do, and can shoot
each other (``-nofriendlyfire`` turns that off; player 1's choice is
used). The other players are drawn as BJ from ``PLAYERS.WL6`` (see
below) when it's next to the game, otherwise with the SS sprites; either
way recolored green, red, gold and white. Another player's shots,
pickups and doors are heard from where that player is. Esc leaves the game and the others play on.
With ``-foodrespawn [seconds]`` (Food comes back in IPXSETUP; player
1's choice) the food, dog food and first aid kits that are picked up
come back after that long (30 seconds if not given); ammo, guns and
treasure don't.
A player who goes quiet (the machine crashed, the network went) is
dropped after 8 seconds and the others play on. A free slot (somebody
left or was dropped) can be taken again by running the same command
(the same ``-nodes``): it finds the game going on and joins it where it
is; back in the same slot with the same name, the score is kept. If
the game is full it waits for a slot.
T starts a chat message (Enter sends, Esc drops it); while typing,
Alt+1 to Alt+0 send the chat macros, which SETUP edits
(``CHATMACS.CFG``).

Deathmatch, over IPX like co-op (2 to 16 players)::

  wolf3d -deathmatch -name Hans [-episode 1] [-level 1] [-skill 2]

No waiting for anyone: the first one to run it starts the game (with
its episode, level and skill), and everyone after that joins it whenever
they like, and leaves (Esc) whenever they like; a newcomer takes a free
slot and gets the game as it is right then. ``-host`` always starts a new
game, ``-join`` waits for one instead of starting it. There are no
enemies, no treasure, keys or extra lives on the map; everybody starts
(and comes back) with every weapon, both keys and 50 rounds, somewhere
at random, and the ammo, food and first aid kits that are picked up come
back after 30 seconds (``-itemrespawn SECONDS``, 0 for never; the game
starter's choice). Anybody (bots too) who dies with ammo drops a
magazine where they fell; that one doesn't come back. The exit is shut. With ``-monsters`` (Enemies in IPXSETUP) the map's
guards, dogs and bosses stay in, and one that's killed comes back where
it started 1 to 2 minutes later, with the respawn (teleport) sound; being killed by one costs no frag.
The game's starter decides. A level ends when somebody gets 20 frags
(``-fraglimit N``, 0 for no limit; Frags to win in IPXSETUP) or after
30 minutes (``-timelimit N``, 0 for never; Time a level in IPXSETUP),
whichever comes first, both the game starter's choice: everything stops
for a few seconds with the scores up and the winner named, then everyone
goes on to the next level together (round the episode's levels, the
secret one too) and the frags start over. The scoreboard shows the
limits and the time left, and there's a warning at 5 minutes, 1 minute
and 10 seconds. The SCORE on the status bar is
your frags (one for a kill, one off if you die without anyone to thank);
Tab's automap also shows everybody's frags and deaths, and so does the
screen while you're dead. Fire or use brings you back after a second,
or wait three. A player whose machine goes quiet (crashed, unplugged) is
dropped after 8 seconds and the rest play on. Names (``-name``, or NAME.CFG, which IPXSETUP writes) are
in the chat, the kills and the score table, in co-op too. IPXSETUP's
network screen has a Co-op / Deathmatch choice and the name.

Bots: ``-bots N`` (Bots in IPXSETUP; the game starter's choice, up to
14) brings N bots into a deathmatch, in SS uniforms of each one's color
(even when the others are BJ), named "Hans (bot)" and so on. They hunt
the nearest player, open doors, find their way round the map and come
back when killed. Hurt ones go for the nearest food or first aid (very
hurt, rather than fight), and low on ammo, for ammo. ``-botskill`` (Bot skill in IPXSETUP) says how good:
0 easy (they walk, look where they're going, are slow on the trigger,
miss a lot and shoot in short bursts), 1 normal (the default), 2 hard,
3 vicious (they see all round, always know where you are, aim well and
don't let up). They never take the last free slot, and when a
newcomer finds the game full one leaves to make room. The arbiter's
machine (the lowest numbered player) works their controls out and sends
them like a player's own, so the others need nothing more; when it
leaves the next one takes them over. Bots, DOS and Linux alike.

Every run adds to ``WOLFLOG.TXT`` (in the game's directory) what it
decided and why: the command line (and what SETUP/IPXSETUP ran), single
player, co-op or deathmatch, the network (interfaces, broadcast
addresses, ``-connect``), which game answered or that nobody did (then a
deathmatch starts a new game, alone till someone joins: it says so on
the screen too), another version of the game being out there, joins,
leaves, levels, kills and chat, and why it quit. On Linux it also goes to
the terminal.

``-widescreen`` (or Widescreen in SETUP's Display screen) is for 16:9
monitors: the game draws its pages in main memory instead of planar VGA
memory and shows them in a 16:9 (or 16:10) VESA mode, 8 bit or 15/16/24/32
bit, linear framebuffer or banked. The 3D view gets wider (432 pixels
instead of 320 at view size 20, the same height, more angle); the status
bar, menus and full screen pictures stay 320 wide in the middle, with
black or matching sides. ``-vesa 848x480`` picks the mode, ``-vesabits``
its depth. Without a wide VESA mode it stays in the normal VGA mode.

``msdos/PLAYERS.WL6`` (copy it next to the exe as ``PLAYERS.WL1``,
``.SOD``... for the other data; the release zip has it named for each)
holds BJ in eight directions standing, walking,
aiming and firing, with pain and death frames. ``msdos/mkplayers.py``
makes it from a sprite sheet laid out like AndersonMiguel1105's "New BJ
Blazkowicz Sprites" (Python 3 with Pillow, NumPy and SciPy)::

  python3 msdos/mkplayers.py bj_sheet.png PLAYERS.WL6 --preview check.png

A player coming back makes a teleport sound: Freedoom's, from
``msdos/RESPAWN.WAD`` next to the exe (its license: ``FREEDOOM.TXT``;
both are in the release zip). Without ``RESPAWN.WAD`` a Doom WAD in
the game's directory is used, and without any it's an effect of our
own. Both need a digitized sound
device; with none, it's the extra life sound.

Sounds fade with distance: past 8 tiles (where the original tables level
off at about half volume) the volume halves every 8 tiles, and a sound
over about 40 tiles away isn't played. That's on the Sound Blaster Pro
(or later) and the Gravis UltraSound; AdLib and PC speaker sounds have no
volume, so those just drop out past that distance.

Volume: Control, Sound Volume in the game's menus (or SETUP's Sound
screen, or ``-sfxvolume 0-20`` / ``-musicvolume 0-20``) sets the sound
effects' and the music's, in steps of 1.5 dB, kept in ``CONFIG``. The
AdLib's is done in the chip (its sound effects channel and the music's
channels turned down apart), so it works on a real AdLib or Sound Blaster
too; the digitized sounds are turned down as they're played (Sound
Blaster, Sound Source, UltraSound), and General MIDI by the channels'
volume controllers. The PC speaker only has on and off on DOS.

Cheats, as in the original: M+L+I (full health, ammo, keys and the chain
gun; the score goes to 0), B+A+T, and Tab+G+F10 for god mode (Spear's,
now in Wolfenstein too). The debug keys need ``goobers`` on the command
line (Spear: ``debugmode``; SETUP's "Debug keys" adds it), then Left
Shift+Alt+Backspace in the game; after that Tab+G god mode, Tab+I free
items, Tab+W warp to a level, Tab+N no clipping (Spear), Tab+S slow
motion, Tab+E end the level, Tab+C count objects, Tab+H hurt yourself
and so on. Tab on its own is still the automap: it goes on or off when
Tab is let go without another key pressed.

Tab shows an automap like Doom's (Tab again: the map over the 3D view,
again: off; ``+`` / ``-`` zoom). It draws the walls around floor you've
seen, doors, the elevator and the players.

``wolf3d /?`` lists the options. Sound and control settings can be set
from the command line (``-sfx``, ``-music``, ``-digi``, ``-mouse``,
``-joystick``, ``-sensitivity``, ``-viewsize``) and are saved when you
quit; ``-defaults`` ignores the ``CONFIG`` file.

General MIDI music, as Bobby Prince wrote it (MIDI) rather than as the
AdLib plays it: Music: General MIDI in the Sound menu (or SETUP, or
``-music midi``), with an MPU-401 at 330h (or the port in ``BLASTER``'s
``P``, or ``-mpu 300``; ``nompu`` to leave it alone). It's driven in UART
mode, like a Sound Canvas, an SB16's MPU-401, a Roland MT-32 (after
MTGM.MID) or DOSBox's ``mpu401=intelligent``. The songs are standard MIDI
files in a ``MUSIC`` directory next to the game: ``msdos/MUSIC`` has
`wolfmidi <https://github.com/ericvids/wolfmidi>`_'s (the game's own songs
converted to General MIDI, made for
`wolfdosmpu <https://github.com/ericvids/wolfdosmpu>`_; ``msdos/WOLFMIDI.TXT``),
and the release zips have it next to each game. Copy it there, or put your
own songs in it: ``MUSIC\CORNER``, ``MUSIC\CORNER.MID`` or
``CORNER.MID`` for the song the AdLib knows as CORNER (any type 0 or 1 file,
any tempo; ``loopStart`` / ``loopEnd`` markers loop part of it). A song
without a file is played on the AdLib, and ``WOLFLOG.TXT`` says which.
CONFIG keeps "AdLib" in id's field, so the original game still reads it.

The Gravis UltraSound works too (``ULTRASND=`` as set by its install;
``nogus`` to ignore it): it has no AdLib chip, so the music and AdLib
sound effects go through an OPL2 in software (DOSBox's dbopl) and are
mixed with the digitized sounds into a stream the card plays from its
own memory. That takes some CPU: a fast 486 or a Pentium.

The built-in CWSDPMI has its swap file turned off (``cwsnoswap.py``
makes CWSPARAM's change when the build fetches it): the game locks its
memory anyway, and on machines with a lot of RAM CWSDPMI would otherwise
page its own page tables to ``C:\CWSDPMI.SWP``, which makes startup
crawl. ``wolf3d -timing`` writes how long each startup step took to
``STARTUP.TXT``.

Needs a 386 with a 387 (or a 486DX or later; else put ``EMU387.DXE``
next to it) and 4 MB of RAM. Runs in plain DOS, FreeDOS, Windows 9x and
DOSBox, not in Windows NT/XP's DOS box.

Linux (SDL2)
------------

The same source builds for Linux: ``wolfsrc/sys_linux.c`` stands in for
the PC. The game still programs the timer chip and hooks the timer and
keyboard interrupts, calls the mouse driver, writes AdLib registers and
draws into the pages in memory (as in the widescreen mode); that file
calls its timer handler from a thread at the rate it set, feeds its
keyboard handler PC scan codes from SDL's key events, answers INT 33h
from SDL's mouse, plays the music and AdLib sounds on an OPL2 in software
(DOSBox's dbopl, as for the Gravis UltraSound), mixes in the digitized
sounds (in stereo) and the PC speaker, shows the page in a window, and
sends the network packets over UDP instead of IPX. Needs a C/C++ compiler
and SDL2 (Debian/Ubuntu: ``sudo apt install build-essential libsdl2-dev``)::

  cd linux
  make                    # ./wolf3d for the .WL6 data
  make VERSION=wl1        # (the same VERSIONs as for DOS: wl6 wl6apo wl1 sod sdm)
  ./wolf3d -data ~/wolf3d # or run it in the directory with the data

``make`` also makes ``setup`` and ``ipxsetup``: the DOS SETUP and
IPXSETUP, in the terminal (same blue screens, same CONFIG, NAME.CFG and
WOLFNET.CFG files; ``-data DIR`` as for the game). They run ``wolf3d``
(or ``spear``) from next to themselves, or from the current directory.
A terminal can't tell Ctrl, Alt or Shift pressed by themselves, so in
the keyboard screen F1 to F4 stand for Ctrl, Alt, left and right Shift.
IPXSETUP's network screen also has a "Connect to" (``-connect``).

The data files can be in upper or lower case. ``-fullscreen`` (or
F11 / Alt+Enter), ``-widescreen`` (a 16:9 view), ``-smooth`` (no square
pixels), ``-nosound``; ``./wolf3d --help`` lists the rest. A click in the
window takes the mouse for turning; F12 (or Shift+Esc) lets it go, and
so does switching to another window. CONFIG and the saved games are the DOS version's formats for
the settings, but saved games only load in the build that made them.

General MIDI music works here too (Music: General MIDI; the songs as for
DOS, in ``MUSIC`` or ``music``): the game drives its MPU-401 as on DOS
and ``sys_midi.c`` answers at 330h, giving the MIDI to one of

- an OPL3 in software playing General MIDI (zenamp's instruments): the
  "classic MIDI" sound of a Sound Blaster 16's FM. Built in, and the default
- FluidSynth with a SoundFont (``-soundfont FILE.sf2``, else FluidSynth's
  default, e.g. Debian / Ubuntu's ``fluid-soundfont-gm``). libfluidsynth is
  opened when it's wanted: it isn't needed to build or run the game
- the system's MIDI: the ALSA sequencer (a hardware synth, FluidSynth or
  TiMidity running as a server, Munt...): the first port that makes sound,
  or ``-mididev alsa:128:0`` / ``alsa:NAME`` for another; or a raw MIDI
  device, ``-mididev /dev/midi1``

SETUP's Sound screen ("General MIDI on") picks one and keeps it in CONFIG;
``-mididev opl|fluidsynth|alsa`` does for one run. If it can't be opened,
the OPL3 plays it (and the terminal says why).

Network games go over UDP port 27135 to the local network (``-port N``
for another). For a game somewhere else, ``-connect host[:port]``; for
co-op with ``-connect``, the others it finds are passed along::

  ./wolf3d -deathmatch -name Hans                     # start or join one
  ./wolf3d -deathmatch -connect 192.168.1.20 -name Fritz
  ./wolf3d -nodes 2 -connect example.org:27135        # co-op

Or over TCP, through a server, for the internet when UDP doesn't get
through (a firewall, or a router that forwards one port to one
machine): one player is the server (TCP port 27135, or the one given)
and the others connect to it; the packets go through the server::

  ./wolf3d -nodes 3 -tcpserver [port]                 # the one the others reach
  ./wolf3d -nodes 3 -tcp example.org[:port]           # everyone else

(Deathmatch the same way.) The server is a player too, and when it
leaves the game ends for the others. TCP doesn't make lag better: a lost
packet holds up the ones after it, so UDP plays better where it works.
TCP is Linux only (the DOS game has IPX).

The others' ping times (there and back, in milliseconds: green, yellow
over 120, red over 250) are on the scores (Tab); P (or ``-ping``) also
keeps them in the top right corner.

Playing with DOS players: the DOS game in DOSBox talks IPX through
DOSBox's IPXNET (IPX packets in UDP, through a server everyone connects
to), and the Linux game can join in. Either DOSBox is the server::

  DOSBox:  IPXNET STARTSERVER 21300            (then WOLF3D -deathmatch ...)
  Linux:   ./wolf3d -deathmatch -ipxnet dosboxhost:21300

or the Linux game is (port 213, DOSBox's default, if it may; else
21300, and it says so)::

  Linux:   ./wolf3d -deathmatch -ipxserver [port]
  DOSBox:  IPXNET CONNECT linuxhost [port]       (then WOLF3D -deathmatch ...)

Co-op (``-nodes``) and deathmatch both work across, either way round, a
deathmatch newcomer included. Everyone needs the same game data version.
IPXSETUP's "Network" line picks UDP, joining an IPXNET server or being
one, or TCP (connecting to a server, or being one). (Ports below 1024 need root on Linux, so pick something like 21300
for DOSBox's server there too.) No joysticks yet.

Windows
-------

The Linux version builds for Windows too: ``sys_linux.c`` and
``sys_midi.c`` have the Windows parts (Winsock for the network, Windows's
MIDI out for "the system's MIDI"), and SETUP / IPXSETUP draw their blue
screens in a console window. It's cross-compiled with MinGW-w64, against
SDL2's MinGW development files (``SDL2-devel-2.x-mingw.tar.gz``), and
linked statically, so the .exe needs no DLLs::

  sudo apt install mingw-w64
  cd windows
  make SDL2=/path/to/SDL2-2.30.9/x86_64-w64-mingw32        # wolf3d.exe, setup.exe
  make SDL2=... VERSION=sod                                  # spear.exe
  make SDL2=... release                                      # release\WL6, WL1, SOD...
  make SDL2=... msi                                          # (needs msitools' wixl)

The GitHub workflow builds it the same way, then the installer
(``wolf3d-windows-x64-*.msi``) with WiX 3, and a portable zip. The
installer is per user (no administrator): it puts a folder for each game
(WL6, WL6APO, WL1, SOD, SDM) in ``%LOCALAPPDATA%\Programs\Wolfenstein 3-D``,
where the data files go (the Start menu's "Game folders" opens it), with
Start menu shortcuts for Wolfenstein 3-D, Spear of Destiny and their
SETUPs. Without data files the game says where to put them. ``-data
FOLDER`` works as on Linux. The options are Linux's, but
``-mididev system`` (or ``system:NAME``) is Windows's MIDI out (the
Microsoft GS Wavetable Synth, a VirtualMIDISynth...), and FluidSynth is
``libfluidsynth-3.dll`` next to the game if it's there.


installer (DeIce) in the root directory.  (Basically a way to
split self-extracting zip files over multiple floppy disks.)
After execution, that installer will create the contents of
the ``WOLFSRC`` directory.  In the "installed" directory, the
the ``README.TXT``, ``RELEASE.TXT``, and ``LICENCE.DOC`` reside
in the ``README`` directory.  They are duplicated below.

Travis "Ash" Bradshaw <travis.bradshaw@idsoftware.com>

February 6, 2012

RELEASE.TXT
-----------

::

  We are releasing this code for the entertainment of the 
  user community.  We don't guarentee that anything even 
  builds in here.  Projects just seem to rot when you leave 
  them alone for long periods of time.

  This is all the source we have relating to the original 
  PC wolfenstein 3D project.  We haven't looked at this 
  stuff in years, and I would probably be horribly embarassed 
  to dig through my old code, so please don't ask any questions 
  about it. The original project was built in borland c++ 3.0.  
  I think some minor changes were required for later versions.

  You will need the data from a released version of wolf or spear 
  to use the exe built from this code.  You can just use a 
  shareware version if you are really cheap.


  Some coding comments in retrospect:

  The ray casting refresh architecture is still reasonably 
  appropriate for the game.  A BSP based texture mapper could 
  go faster, but ray casting was a lot simpler to do at the time.

  The dynamically compiled scaling routines are now a Bad Thing.  
  On uncached machines (the original target) they are the fastest 
  possible way to scale walls, but on modern processors you just 
  wind up thrashing the code cash and wrecking performance.  
  A simple looping texture mapper would be faster on 486+ machines.

  The whole page manager caching scheme is unecessarily complex.

  Way too many #ifdefs in the code!


  Some project ideas with this code:

  Add new monsters or weapons.

  Add taller walls and vertical motion.   This should only be 
  done if the texture mapper is rewritten.

  Convert to a 32 bit compiler.  This would be a fair amount 
  of work, but I would hate to even mess with crusty old 16 
  bit code.  The code would get a LOT smaller.

  Make a multi-player game that runs on DOOM sersetup / ipxsetup drivers.


  Have fun...

  John Carmack
  Technical Director
  Id Software

README.TXT
----------

NOTES:

This version will compile under BORLAND C++ 3.0/3.1 and compiled perfectly
before it was uploaded. 

Please do not send your questions to id Software.

LICENCE.DOC
-----------

 :: 
  	LIMITED USE SOFTWARE LICENSE AGREEMENT

  	This Limited Use Software License Agreement (the "Agreement") 
  is a legal agreement between you, the end-user, and Id Software, Inc. 
  ("ID").  By continuing the downloading of this Wolfenstein 3D 
  (the "Trademark") software material, which includes source code 
  (the "Source Code"), artwork data, music and software tools 
  (collectively, the "Software"), you are agreeing to be bound by the 
  terms of this Agreement.  If you do not agree to the terms of this 
  Agreement, promptly destroy the Software you may have downloaded.  

  ID SOFTWARE LICENSE

  	Grant of License.  ID grants to you the right to use one (1) 
  copy of the Software on a single computer.  You have no ownership or 
  proprietary rights in or to the Software, or the Trademark.  For purposes 
  of this section, "use" means loading the Software into RAM, as well as 
  installation on a hard disk or other storage device.  The Software, 
  together with any archive copy thereof, shall be destroyed when no longer 
  used in accordance with this Agreement, or when the right to use the 
  Software is terminated.  You agree that the Software will not be shipped, 
  transferred or exported into any country in violation of the U.S. 
  Export Administration Act (or any other law governing such matters) and 
  that you will not utilize, in any other manner, the Software in violation 
  of any applicable law.

  	Permitted Uses.  For educational purposes only, you, the end-user, 
  may use portions of the Source Code, such as particular routines, to 
  develop your own software, but may not duplicate the Source Code, except 
  as noted in paragraph 4.  The limited right referenced in the preceding 
  sentence is hereinafter referred to as "Educational Use."  By so exercising 
  the Educational Use right you shall not obtain any ownership, copyright,
  proprietary or other interest in or to the Source Code, or any portion of
  the Source Code.  You may dispose of your own software in your sole
  discretion.  With the exception of the Educational Use right, you may not
  otherwise use the Software, or an portion of the Software, which includes
  the Source Code, for commercial gain.

  	Prohibited Uses:  Under no circumstances shall you, the end-user, 
  be permitted, allowed or authorized to commercially exploit the Software.
  Neither you nor anyone at your direction shall do any of the following acts
  with regard to the Software, or any portion thereof:

  	Rent;

  	Sell;

  	Lease;

  	Offer on a pay-per-play basis;

  	Distribute for money or any other consideration; or

  	In any other manner and through any medium whatsoever commercially 
  exploit or use for any commercial purpose.

  Notwithstanding the foregoing prohibitions, you may commercially exploit the
  software you develop by exercising the Educational Use right, referenced in
  paragraph 2. hereinabove. 

  	Copyright.  The Software and all copyrights related thereto 
  (including all characters and other images generated by the Software 
  or depicted in the Software) are owned by ID and is protected by 
  United States copyright laws and international treaty provisions.  
  Id shall retain exclusive ownership and copyright in and to the Software 
  and all portions of the Software and you shall have no ownership or other 
  proprietary interest in such materials. You must treat the Software like 
  any other copyrighted material, except that you may either (a) make one 
  copy of the Software solely for back-up or archival purposes, or (b) 
  transfer the Software to a single hard disk provided you keep the original 
  solely for back-up or archival purposes.  You may not otherwise reproduce, 
  copy or disclose to others, in whole or in any part, the Software.  You 
  may not copy the written materials accompanying the Software.  You agree 
  to use your best efforts to see that any user of the Software licensed 
  hereunder complies with this Agreement.

  	NO WARRANTIES.  ID DISCLAIMS ALL WARRANTIES, BOTH EXPRESS IMPLIED,
  INCLUDING BUT NOT LIMITED TO, IMPLIED WARRANTIES OF MERCHANTABILITY AND
  FITNESS FOR A PARTICULAR PURPOSE WITH RESPECT TO THE SOFTWARE.  THIS LIMITED
  WARRANTY GIVES YOU SPECIFIC LEGAL RIGHTS.  YOU MAY HAVE OTHER RIGHTS WHICH
  VARY FROM JURISDICTION TO JURISDICTION.  ID DOES NOT WARRANT THAT THE
  OPERATION OF THE SOFTWARE WILL BE UNINTERRUPTED, ERROR FREE OR MEET YOUR
  SPECIFIC REQUIREMENTS.  THE WARRANTY SET FORTH ABOVE IS IN LIEU OF ALL OTHER
  EXPRESS WARRANTIES WHETHER ORAL OR WRITTEN.  THE AGENTS, EMPLOYEES,
  DISTRIBUTORS, AND DEALERS OF ID ARE NOT AUTHORIZED TO MAKE MODIFICATIONS TO
  THIS WARRANTY, OR ADDITIONAL WARRANTIES ON BEHALF OF ID. 

  	Exclusive Remedies.  The Software is being offered to you free of any
  charge.  You agree that you have no remedy against ID, its affiliates,
  contractors, suppliers, and agents for loss or damage caused by any defect
  or failure in the Software regardless of the form of action, whether in
  contract, tort, includinegligence, strict liability or otherwise, with
  regard to the Software.  This Agreement shall be construed in accordance
  with and governed by the laws of the State of Texas.  Copyright and other
  proprietary matters will be governed by United States laws and international
  treaties.  IN ANY CASE, ID SHALL NOT BE LIABLE FOR LOSS OF DATA, LOSS OF
  PROFITS, LOST SAVINGS, SPECIAL, INCIDENTAL, CONSEQUENTIAL, INDIRECT OR OTHER
  SIMILAR DAMAGES ARISING FROM BREACH OF WARRANTY, BREACH OF CONTRACT,
  NEGLIGENCE, OR OTHER LEGAL THEORY EVEN IF ID OR ITS AGENT HAS BEEN ADVISED
  OF THE POSSIBILITY OF SUCH DAMAGES, OR FOR ANY CLAIM BY ANY OTHER PARTY.
  Some jurisdictions do not allow the exclusion or limitation of incidental or
  consequential damages, so the above limitation or exclusion may not apply to
  you.

  	General Provisions.  Neither this Agreement nor any part or portion 
  hereof shall be assigned, sublicensed or otherwise transferred by you.  
  Should any provision of this Agreement be held to be void, invalid, 
  unenforceable or illegal by a court, the validity and enforceability of the 
  other provisions shall not be affected thereby.  If any provision is 
  determined to be unenforceable, you agree to a modification of such 
  provision to provide for enforcement of the provision's intent, to the 
  extent permitted by applicable law.  Failure of a party to enforce any 
  provision of this Agreement shall not constitute or be construed as a 
  waiver of such provision or of the right to enforce such provision.  If 
  you fail to comply with any terms of this Agreement, YOUR LICENSE IS 
  AUTOMATICALLY TERMINATED and you agree to the issuance of an injunction 
  against you in favor of Id.  You agree that Id shall not have to post 
  bond or other security to obtain an injunction against you to prohibit 
  you from violating Id's rights.

  	YOU ACKNOWLEDGE THAT YOU HAVE READ THIS AGREEMENT, THAT YOU 
  UNDERSTAND THIS AGREEMENT, AND UNDERSTAND THAT BY CONTINUING THE 
  DOWNLOADING OF THE SOFTWARE, YOU AGREE TO BE BOUND BY THIS AGREEMENT'S 
  TERMS AND CONDITIONS. YOU FURTHER AGREE THAT, EXCEPT FOR WRITTEN SEPARATE 
  AGREEMENTS BETWEEN ID AND YOU, THIS AGREEMENT IS A COMPLETE AND EXCLUSIVE 
  STATEMENT OF THE RIGHTS AND LIABILITIES OF THE PARTIES.  THIS AGREEMENT 
  SUPERSEDES ALL PRIOR ORAL AGREEMENTS, PROPOSALS OR UNDERSTANDINGS, AND 
  ANY OTHER COMMUNICATIONS BETWEEN ID AND YOU RELATING TO THE SUBJECT MATTER 
  OF THIS AGREEMENT 
  
