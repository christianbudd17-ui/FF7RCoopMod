FF7R CO-OP MOD ON LINUX / STEAM DECK - QUICK START (beta)
==========================================================
Windows players: you don't need this folder.

The game runs through Proton (Wine). Proton uses its own xinput1_3.dll unless you tell it to use the mod's - until
you do, the mod never loads (no FF7RCoopMod.ini or FF7RCoopMod_Coop.log appears in the game folder).

1. INSTALL - open a terminal in this folder and run:
     sh install_linux.sh
   It finds the game (every Steam library, also Flatpak / Snap Steam; Epic's Linux launcher; Heroic), copies the mod and
   the settings app into the game folder, and prints the one step that's left for your launcher.
   Or copy by hand: everything in "Copy into game folder", plus FF7RCoopMod_Settings.pyw and FF7RCoopMod_Settings.sh
   from this folder, into the game's End/Binaries/Win64 folder (the one with ff7remake_.exe).

2. REQUIRED - tell Proton to load the mod:
   - Steam: right-click the game > Properties > General > Launch Options:
       WINEDLLOVERRIDES="xinput1_3=n,b" %command%
     Also in Properties > Controller: "Disable Steam Input" for this game.
   - Heroic / Lutris / Bottles: add the environment variable  WINEDLLOVERRIDES  =  xinput1_3=n,b  to the game.
   - Epic's own Linux launcher (no launch options): close the game, back up
       ~/.local/share/com.epicgames.eglv2/compat/compatdata/<long id>/pfx/user.reg
     and add these two lines at the end:
       [Software\\Wine\\AppDefaults\\ff7remake_.exe\\DllOverrides]
       "xinput1_3"="native,builtin"

3. START THE GAME once with your controllers plugged in. FF7RCoopMod_Coop.log in the game folder shows the mod loaded.

4. SETTINGS APP - needs Python 3 with Tk (Ubuntu / Debian: sudo apt install python3-tk). In the game folder run:
     sh FF7RCoopMod_Settings.sh
   On Linux it lists the controllers the mod found in the game's last session (step 3). Live button display and
   "press a button" learning only work on Windows.

PlayStation controllers on Ubuntu / Debian also need:  sudo apt install steam-devices   (then unplug and replug the pad).

More detail: README.txt, section "LINUX / STEAM DECK". Problems: please send FF7RCoopMod_Coop.log.
