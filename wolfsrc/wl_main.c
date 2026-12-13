// WL_MAIN.C

#include <conio.h>
#include "wl_def.h"
#pragma hdrstop


/*
=============================================================================

						   WOLFENSTEIN 3-D

					  An Id Software production

						   by John Carmack

=============================================================================
*/

/*
=============================================================================

						 LOCAL CONSTANTS

=============================================================================
*/


#define FOCALLENGTH     (0x5700l)               // in global coordinates
#define VIEWGLOBAL      0x10000                 // globals visable flush to wall

#define VIEWWIDTH       256                     // size of view window
#define VIEWHEIGHT      144

/*
=============================================================================

						 GLOBAL VARIABLES

=============================================================================
*/

char            str[80],str2[20];
int				tedlevelnum;
boolean         tedlevel;
boolean         nospr;
boolean         IsA386;
int                     dirangle[9] = {0,ANGLES/8,2*ANGLES/8,3*ANGLES/8,4*ANGLES/8,
	5*ANGLES/8,6*ANGLES/8,7*ANGLES/8,ANGLES};

//
// proejection variables
//
fixed           focallength;
unsigned        screenofs;
int             viewwidth;
int             viewheight;
int             centerx;
int             shootdelta;                     // pixels away from centerx a target can be
fixed           scale,maxslope;
long            heightnumerator;
int                     minheightdiv;


void            Quit (char *error);

boolean         startgame,loadedgame,virtualreality;
int             mouseadjustment;

char	configname[13]="CONFIG.";


/*
=============================================================================

						 LOCAL VARIABLES

=============================================================================
*/


/*
====================
=
= CfgRead / CfgWrite
=
= The config file holds 16 bit ints, enums and booleans, as the 16 bit
= version wrote them, so the two can share a CONFIG file
=
====================
*/

int		mididev;		// Linux: 0 an OPL3 in software, 1 FluidSynth, 2 the system's MIDI

static int CfgRead (int file)
{
	short	value = 0;

	read (file,&value,sizeof(value));
	return value;
}

static void CfgReadArray (int file, int *array, int count)
{
	while (count--)
		*array++ = CfgRead (file);
}

static void CfgWrite (int file, int value)
{
	short	v = value;

	write (file,&v,sizeof(v));
}

static void CfgWriteArray (int file, int *array, int count)
{
	while (count--)
		CfgWrite (file,*array++);
}


/*
====================
=
= ArgValue / ArgIs
=
= Settings from the command line: -music off, /music=off and music:off
= all work
=
====================
*/

static char *ArgValue (char *name)
{
	int		i,len;
	char	*a;

	len = strlen (name);
	for (i=1;i<_argc;i++)
	{
		a = _argv[i];
		while (*a == '-' || *a == '/')
			a++;
		if (strnicmp (a,name,len))
			continue;
		a += len;
		if (*a == '=' || *a == ':')
			return a+1;
		if (!*a && i+1 < _argc)
			return _argv[i+1];
	}
	return NULL;
}

static boolean ArgPresent (char *name)
{
	int		i;
	char	*a;

	for (i=1;i<_argc;i++)
	{
		a = _argv[i];
		while (*a == '-' || *a == '/')
			a++;
		if (!stricmp (a,name))
			return true;
	}
	return false;
}


/*
====================
=
= StartArgs
=
= Single player: -episode N, -level N or -skill 0-3 starts that game
= straight away (SETUP's "Single player game")
=
====================
*/

static boolean StartArgs (void)
{
	if (ArgValue ("nodes") || ArgPresent ("deathmatch") || ArgPresent ("dm"))
		return false;
	return ArgValue ("episode") || ArgValue ("level") || ArgValue ("skill");
}

static boolean ArgIs (char *value, char *word)
{
	return value && !stricmp (value,word);
}


/*
====================
=
= ShowHelp
=
= /? -? -h --help
=
====================
*/

static void ShowHelp (void)
{
	int		i;
	char	*a;

	for (i=1;i<_argc;i++)
	{
		a = _argv[i];
		if (!strcmp (a,"/?") || !strcmp (a,"-?") || !stricmp (a,"/h")
		|| !stricmp (a,"-h") || !stricmp (a,"-help") || !stricmp (a,"--help"))
			break;
	}
	if (i == _argc)
		return;

#ifdef SYS_SDL
	printf (
"Usage: %s [options]\n"
"\n"
"  -data DIR                the game's files are in DIR (its CONFIG and saved\n"
"                           games go there too); else the current directory\n"
"  -fullscreen              full screen (Alt+Enter switches)\n"
"  -widescreen              a wider (16:9) view; -vesa WxH for another shape\n"
"  -smooth                  smooth scaling instead of square pixels\n"
"  -nosound                 no sound at all\n"
"\n"
"Settings (saved to the CONFIG file when you quit):\n"
"  -sfx off|pc|adlib        sound effects\n"
"  -music off|adlib|midi    music (midi: General MIDI, from MUSIC/ (wolfmidi's\n"
"                           songs) or NAME.MID; a song without one: AdLib)\n"
"  -mididev opl|fluidsynth|alsa\n"
"                           what plays the MIDI: an OPL3 in software (the default),\n"
"                           FluidSynth (-soundfont FILE.sf2), or the system's MIDI\n"
"                           (the ALSA sequencer: alsa, alsa:CLIENT:PORT, or a\n"
"                           device like /dev/midi1); else SETUP's choice\n"
"  -digi off|sb             digitized sound\n"
"  -mouse on|off            -sensitivity 0-20\n"
"  -viewsize 4-20           size of the 3D view (20: no border)\n"
"  -sfxvolume 0-20          sound effects volume (20: full)\n"
"  -musicvolume 0-20        music volume (20: full)\n"
"  -defaults                ignore the CONFIG file\n"
"  nowait                   skip the intro screens; nomouse: don't use the mouse\n"
"  -episode N -level N -skill 0-3\n"
"                           single player: start that level straight away\n"
"  goobers (Spear: debugmode)\n"
"                           let Left Shift+Alt+Backspace turn the debug keys on\n"
"\n"
"Network games (UDP, port 27135; -port N for another):\n"
"  -nodes 2-4 [-episode N] [-level N] [-skill 0-3] [-nofriendlyfire]\n"
"                           co-op: waits for that many players\n"
"  -foodrespawn [SECONDS]   co-op: food and first aid come back (30 s; player 1's)\n"
"  -deathmatch [-episode N] [-level N] [-skill 0-3]\n"
"                           joins a deathmatch (up to 16 players) or starts one\n"
"                           (-host: start one; -join: wait for one)\n"
"  -monsters                deathmatch with the map's enemies, back 1-2 minutes\n"
"  -timelimit N             deathmatch: the next level after N minutes (30; 0: never)\n"
"  -fraglimit N             deathmatch: N frags win the level (20; 0: no limit)\n"
"  -itemrespawn [SECONDS]   deathmatch: picked up items come back (30 s; 0: never)\n"
"  -bots N                  deathmatch: N bots join (0-14; they leave to make room\n"
"                           for players)\n"
"  -botskill 0-3            how good they are: easy, normal (1), hard, vicious\n"
"                           after they're killed (the starter's choice)\n"
"  -name NAME               what the others see (else NAME.CFG)\n"
"  -connect HOST[:PORT]     a game that's not on the local network\n"
"  -ipxnet HOST[:PORT]      play with DOS players: IPX through DOSBox's IPXNET\n"
"                           server (IPXNET STARTSERVER) instead of UDP\n"
"  -ipxserver [PORT]        be that server (DOSBox: IPXNET CONNECT this-host)\n"
"  -tcp HOST[:PORT]         over TCP instead, through a -tcpserver (for the\n"
"                           internet, when UDP doesn't get through)\n"
"  -tcpserver [PORT]        be that server, on TCP port 27135 or PORT\n"
"  -ping                    show the ping times in the corner (P in the game switches them)\n"
"  -netlog                  write NETLOG.TXT\n",
		_argv[0]);
#else
	printf (
"Usage: %s [options]\n"
"\n"
"Settings (saved to the CONFIG file when you quit):\n"
"  -sfx off|pc|adlib        sound effects\n"
"  -music off|adlib|midi    music (midi: General MIDI on an MPU-401, from\n"
"                           MUSIC\\ (wolfmidi's songs) or NAME.MID; a song\n"
"                           without one: AdLib)\n"
"  -digi off|sb|ss          digitized sound (Sound Blaster, Sound Source)\n"
"  -mouse on|off            -joystick off|1|2\n"
"  -sensitivity 0-20        mouse sensitivity (10-20: faster than the original)\n"
"  -viewsize 4-20           size of the 3D view (20: no border)\n"
"  -sfxvolume 0-20          sound effects volume (20: full)\n"
"  -musicvolume 0-20        music volume (20: full)\n"
"  -defaults                ignore the CONFIG file (detect the hardware)\n"
"  -timing                  write how long each startup step took to STARTUP.TXT\n"
"  -widescreen              a 16:9 (or 16:10) VESA mode with a wider view\n"
"  -vesa WxH                widescreen in that VESA mode; -vesabits 8|15|16|24|32\n"
"\n"
"Hardware (as in the original):\n"
"  nowait                   skip the intro screens\n"
"  noal nosb nopro noss     don't use AdLib / Sound Blaster / SB Pro mixer /\n"
"                           Sound Source\n"
"  nogus                    don't use the Gravis UltraSound (ULTRASND=)\n"
"  -mpu 330                 the MPU-401's port (else BLASTER's P, else 330)\n"
"  nompu                    don't use the MPU-401\n"
"  sst ss1 ss2 ss3          Sound Source: Tandy / LPT1-3\n"
"  nomouse nojoys           don't use the mouse / joysticks\n"
"  Sound Blaster settings come from BLASTER= (e.g. A220 I5 D1)\n"
"  -episode N -level N -skill 0-3\n"
"                           single player: start that level straight away\n"
"  goobers (Spear: debugmode)\n"
"                           let Left Shift+Alt+Backspace turn the debug keys on\n"
"\n"
"Network games over IPX:\n"
"  -nodes 2-4 [-episode N] [-level N] [-skill 0-3] [-nofriendlyfire]\n"
"                           co-op: waits for that many players\n"
"  -foodrespawn [SECONDS]   co-op: food and first aid come back (30 s; player 1's)\n"
"  -deathmatch [-episode N] [-level N] [-skill 0-3]\n"
"                           joins a deathmatch (up to 16 players) or starts one\n"
"                           (-host: start one; -join: wait for one)\n"
"  -monsters                deathmatch with the map's enemies, back 1-2 minutes\n"
"  -timelimit N             deathmatch: the next level after N minutes (30; 0: never)\n"
"  -fraglimit N             deathmatch: N frags win the level (20; 0: no limit)\n"
"  -itemrespawn [SECONDS]   deathmatch: picked up items come back (30 s; 0: never)\n"
"  -bots N                  deathmatch: N bots join (0-14; they leave to make room\n"
"                           for players)\n"
"  -botskill 0-3            how good they are: easy, normal (1), hard, vicious\n"
"                           after they're killed (the starter's choice)\n"
"  -name NAME               what the others see (else NAME.CFG)\n"
"  -netlog                  write NETLOG.TXT\n",
		_argv[0]);
#endif
	exit (0);
}


/*
====================
=
= CommandLineConfig
=
= -sfx, -music... override what CONFIG or the hardware check said
=
====================
*/

static int	cfgsfxvol = MAXVOLUME,cfgmusicvol = MAXVOLUME;	// till the sound's going

static void CommandLineConfig (SDMode *sd, SMMode *sm, SDSMode *sds)
{
	char	*v;

	v = ArgValue ("sfx");
	if (ArgIs (v,"off"))
		*sd = sdm_Off;
	else if (ArgIs (v,"pc"))
		*sd = sdm_PC;
	else if (ArgIs (v,"adlib") && (AdLibPresent || SoundBlasterPresent))
		*sd = sdm_AdLib;

	v = ArgValue ("music");
	if (ArgIs (v,"off"))
		*sm = smm_Off;
	else if (ArgIs (v,"adlib") && (AdLibPresent || SoundBlasterPresent))
		*sm = smm_AdLib;
	else if ((ArgIs (v,"midi") || ArgIs (v,"mpu") || ArgIs (v,"gm")) && MIDIPresent)
		*sm = smm_MIDI;

	v = ArgValue ("digi");
	if (ArgIs (v,"off"))
		*sds = sds_Off;
	else if (ArgIs (v,"sb") && SoundBlasterPresent)
		*sds = sds_SoundBlaster;
	else if (ArgIs (v,"ss") && SoundSourcePresent)
		*sds = sds_SoundSource;

	v = ArgValue ("mouse");
	if (ArgIs (v,"off"))
		mouseenabled = false;
	else if (ArgIs (v,"on") && MousePresent)
		mouseenabled = true;

	v = ArgValue ("joystick");
	if (ArgIs (v,"off"))
		joystickenabled = false;
	else if ((ArgIs (v,"1") || ArgIs (v,"2")) && JoysPresent[*v-'1'])
	{
		joystickenabled = true;
		joystickport = *v-'1';
	}

	v = ArgValue ("sensitivity");
	if (v && atoi (v) >= 0 && atoi (v) <= MAXMOUSEADJ)
		mouseadjustment = atoi (v);

	v = ArgValue ("viewsize");
	if (v && atoi (v) >= 4 && atoi (v) <= 20)
		viewsize = atoi (v);

	v = ArgValue ("sfxvolume");
	if (v && isdigit (*v) && atoi (v) <= MAXVOLUME)
		cfgsfxvol = atoi (v);
	v = ArgValue ("musicvolume");
	if (v && isdigit (*v) && atoi (v) <= MAXVOLUME)
		cfgmusicvol = atoi (v);
}


/*
====================
=
= ReadConfig
=
====================
*/

void ReadConfig(void)
{
	int                     file;
	SDMode          sd;
	SMMode          sm;
	SDSMode         sds;
	boolean			midimusic;


	if ( !ArgPresent ("defaults") && (file = open(configname,O_BINARY | O_RDONLY)) != -1)
	{
	//
	// valid config file
	//
		read(file,Scores,sizeof(HighScore) * MaxScores);

		sd = CfgRead(file);
		sm = CfgRead(file);
		sds = CfgRead(file);

		mouseenabled = CfgRead(file);
		joystickenabled = CfgRead(file);
		joypadenabled = CfgRead(file);
		joystickprogressive = CfgRead(file);
		joystickport = CfgRead(file);

		CfgReadArray(file,dirscan,4);
		CfgReadArray(file,buttonscan,NUMBUTTONS);
		CfgReadArray(file,buttonmouse,4);
		CfgReadArray(file,buttonjoy,4);

		viewsize = CfgRead(file);
		mouseadjustment = CfgRead(file);
		keystrafe = CfgRead(file) == 1;		// (after id's fields: 0 if it isn't there)
		midimusic = CfgRead(file) == 1;		// General MIDI (id's field says AdLib)
		mididev = CfgRead(file);			// Linux: what plays it
		cfgsfxvol = CfgRead(file) - 1;		// volumes, +1 (0: not there, so full)
		cfgmusicvol = CfgRead(file) - 1;

		close(file);

		if (cfgsfxvol < 0 || cfgsfxvol > MAXVOLUME)
			cfgsfxvol = MAXVOLUME;
		if (cfgmusicvol < 0 || cfgmusicvol > MAXVOLUME)
			cfgmusicvol = MAXVOLUME;

		// don't trust a damaged file
		if (sd < sdm_Off || sd > sdm_AdLib)
			sd = sdm_PC;
		if (sm < smm_Off || sm > smm_AdLib)
			sm = smm_Off;
		if (sds < sds_Off || sds > sds_SoundBlaster)
			sds = sds_Off;
		if (joystickport < 0 || joystickport > 1)
			joystickport = 0;
		if (viewsize < 4 || viewsize > 20)
			viewsize = 15;
		if (mouseadjustment < 0 || mouseadjustment > MAXMOUSEADJ)
			mouseadjustment = 5;

		if (sd == sdm_AdLib && !AdLibPresent && !SoundBlasterPresent)
			sd = sdm_PC;
		if (sm == smm_AdLib && midimusic && MIDIPresent)
			sm = smm_MIDI;		// (with no MPU-401 now: the AdLib)
		if (sm == smm_AdLib && !AdLibPresent && !SoundBlasterPresent)
			sm = smm_Off;		// id's code set sd twice here
		if (mididev < 0 || mididev > 2)
			mididev = 0;

		if ((sds == sds_SoundBlaster && !SoundBlasterPresent) ||
			(sds == sds_SoundSource && !SoundSourcePresent))
			sds = sds_Off;

		if (!MousePresent)
			mouseenabled = false;
		if (!JoysPresent[joystickport])
			joystickenabled = false;

		MainMenu[6].active=1;
		MainItems.curpos=0;
	}
	else
	{
	//
	// no config file, so select by hardware
	//
		if (SoundBlasterPresent || AdLibPresent)
		{
			sd = sdm_AdLib;
			sm = smm_AdLib;
		}
		else
		{
			sd = sdm_PC;
			sm = smm_Off;
		}

		if (SoundBlasterPresent)
			sds = sds_SoundBlaster;
		else if (SoundSourcePresent)
			sds = sds_SoundSource;
		else
			sds = sds_Off;

		if (MousePresent)
			mouseenabled = true;

		joystickenabled = false;
		joypadenabled = false;
		joystickport = 0;
		joystickprogressive = false;

		viewsize = 15;
		mouseadjustment=5;
	}

	CommandLineConfig (&sd,&sm,&sds);

	SD_SetMusicMode (sm);
	SD_SetSoundMode (sd);
	SD_SetDigiDevice (sds);
	SD_SetVolume (cfgsfxvol,cfgmusicvol);

	GameLog ("Music: %s%s",MusicMode == smm_MIDI ? "General MIDI" : MusicMode == smm_AdLib ? "AdLib" : "off",
		MIDIPresent ? "" : " (no MPU-401: no General MIDI)");

}


/*
====================
=
= WriteConfig
=
====================
*/

void WriteConfig(void)
{
	int                     file;

	file = open(configname,O_CREAT | O_TRUNC | O_BINARY | O_WRONLY,
				S_IREAD | S_IWRITE | S_IFREG);

	if (file != -1)
	{
		write(file,Scores,sizeof(HighScore) * MaxScores);

		CfgWrite(file,SoundMode);
		CfgWrite(file,MusicMode == smm_MIDI ? smm_AdLib : MusicMode);	// what id's game knows
		CfgWrite(file,DigiMode);

		CfgWrite(file,mouseenabled);
		CfgWrite(file,joystickenabled);
		CfgWrite(file,joypadenabled);
		CfgWrite(file,joystickprogressive);
		CfgWrite(file,joystickport);

		CfgWriteArray(file,dirscan,4);
		CfgWriteArray(file,buttonscan,NUMBUTTONS);
		CfgWriteArray(file,buttonmouse,4);
		CfgWriteArray(file,buttonjoy,4);

		CfgWrite(file,viewsize);
		CfgWrite(file,mouseadjustment);
		CfgWrite(file,keystrafe);
		CfgWrite(file,MusicMode == smm_MIDI);
		CfgWrite(file,mididev);
		CfgWrite(file,sfxvolume+1);
		CfgWrite(file,musicvolume+1);

		close(file);
	}
}


//===========================================================================


/*
========================
=
= Patch386
=
= Patched ldiv to use 32 bit instructions. A DJGPP program is 32 bit code,
= so there's nothing to patch.
=
========================
*/

void Patch386 (void)
{
	IsA386 = true;
}

//===========================================================================

/*
=====================
=
= NewGame
=
= Set up new game to start from the beginning
=
=====================
*/

void NewGame (int difficulty,int episode)
{
	memset (&gamestate,0,sizeof(gamestate));
	gamestate.difficulty = difficulty;
	gamestate.weapon = gamestate.bestweapon
		= gamestate.chosenweapon = wp_pistol;
	gamestate.health = 100;
	gamestate.ammo = STARTAMMO;
	gamestate.lives = 3;
	gamestate.nextextra = EXTRAPOINTS;
	gamestate.episode=episode;

	startgame = true;
}

//===========================================================================

void DiskFlopAnim(int x,int y)
{
 static char which=0;
 if (!x && !y)
   return;
 VWB_DrawPic(x,y,C_DISKLOADING1PIC+which);
 VW_UpdateScreen();
 which^=1;
}


long DoChecksum(byte far *source,unsigned size,long checksum)
{
 unsigned i;

 for (i=0;i<size-1;i++)
   checksum += source[i]^source[i+1];

 return checksum;
}


/*
==================
=
= SaveTheGame
=
==================
*/

boolean SaveTheGame(int file,int x,int y)
{
	struct diskfree_t dfree;
	long avail,size,checksum;
	objtype *ob,nullobj;


	if (_dos_getdiskfree(0,&dfree))
	  Quit("Error in _dos_getdiskfree call");

	avail = (long)dfree.avail_clusters *
			dfree.bytes_per_sector *
			dfree.sectors_per_cluster;

	size = 0;
	for (ob = player; ob ; ob=ob->next)
	  size += sizeof(*ob);
	size += sizeof(nullobj);

	size += sizeof(gamestate) +
			sizeof(LRstruct)*8 +
			sizeof(tilemap) +
			sizeof(actorat) +
			sizeof(laststatobj) +
			sizeof(statobjlist) +
			sizeof(doorposition) +
			sizeof(pwallstate) +
			sizeof(pwallx) +
			sizeof(pwally) +
			sizeof(pwalldir) +
			sizeof(pwallpos);

	if (avail < size)
	{
	 Message(STR_NOSPACE1"\n"
			 STR_NOSPACE2);
	 return false;
	}

	checksum = 0;


	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)&gamestate,sizeof(gamestate));
	checksum = DoChecksum((byte far *)&gamestate,sizeof(gamestate),checksum);

	DiskFlopAnim(x,y);
#ifdef SPEAR
	CA_FarWrite (file,(void far *)&LevelRatios[0],sizeof(LRstruct)*20);
	checksum = DoChecksum((byte far *)&LevelRatios[0],sizeof(LRstruct)*20,checksum);
#else
	CA_FarWrite (file,(void far *)&LevelRatios[0],sizeof(LRstruct)*8);
	checksum = DoChecksum((byte far *)&LevelRatios[0],sizeof(LRstruct)*8,checksum);
#endif

	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)tilemap,sizeof(tilemap));
	checksum = DoChecksum((byte far *)tilemap,sizeof(tilemap),checksum);
	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)actorat,sizeof(actorat));
	checksum = DoChecksum((byte far *)actorat,sizeof(actorat),checksum);

	CA_FarWrite (file,(void far *)areaconnect,sizeof(areaconnect));
	CA_FarWrite (file,(void far *)areabyplayer,sizeof(areabyplayer));

	for (ob = player ; ob ; ob=ob->next)
	{
	 DiskFlopAnim(x,y);
	 CA_FarWrite (file,(void far *)ob,sizeof(*ob));
	}
	nullobj.active = ac_badobject;          // end of file marker
	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)&nullobj,sizeof(nullobj));



	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)&laststatobj,sizeof(laststatobj));
	checksum = DoChecksum((byte far *)&laststatobj,sizeof(laststatobj),checksum);
	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)statobjlist,sizeof(statobjlist));
	checksum = DoChecksum((byte far *)statobjlist,sizeof(statobjlist),checksum);

	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)doorposition,sizeof(doorposition));
	checksum = DoChecksum((byte far *)doorposition,sizeof(doorposition),checksum);
	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)doorobjlist,sizeof(doorobjlist));
	checksum = DoChecksum((byte far *)doorobjlist,sizeof(doorobjlist),checksum);

	DiskFlopAnim(x,y);
	CA_FarWrite (file,(void far *)&pwallstate,sizeof(pwallstate));
	checksum = DoChecksum((byte far *)&pwallstate,sizeof(pwallstate),checksum);
	CA_FarWrite (file,(void far *)&pwallx,sizeof(pwallx));
	checksum = DoChecksum((byte far *)&pwallx,sizeof(pwallx),checksum);
	CA_FarWrite (file,(void far *)&pwally,sizeof(pwally));
	checksum = DoChecksum((byte far *)&pwally,sizeof(pwally),checksum);
	CA_FarWrite (file,(void far *)&pwalldir,sizeof(pwalldir));
	checksum = DoChecksum((byte far *)&pwalldir,sizeof(pwalldir),checksum);
	CA_FarWrite (file,(void far *)&pwallpos,sizeof(pwallpos));
	checksum = DoChecksum((byte far *)&pwallpos,sizeof(pwallpos),checksum);

	//
	// WRITE OUT CHECKSUM
	//
	CA_FarWrite (file,(void far *)&checksum,sizeof(checksum));

	return(true);
}

//===========================================================================

/*
==================
=
= LoadTheGame
=
==================
*/

boolean LoadTheGame(int file,int x,int y)
{
	long checksum,oldchecksum;
	objtype *ob,nullobj;


	checksum = 0;

	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)&gamestate,sizeof(gamestate));
	checksum = DoChecksum((byte far *)&gamestate,sizeof(gamestate),checksum);

	DiskFlopAnim(x,y);
#ifdef SPEAR
	CA_FarRead (file,(void far *)&LevelRatios[0],sizeof(LRstruct)*20);
	checksum = DoChecksum((byte far *)&LevelRatios[0],sizeof(LRstruct)*20,checksum);
#else
	CA_FarRead (file,(void far *)&LevelRatios[0],sizeof(LRstruct)*8);
	checksum = DoChecksum((byte far *)&LevelRatios[0],sizeof(LRstruct)*8,checksum);
#endif

	DiskFlopAnim(x,y);
	SetupGameLevel ();

	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)tilemap,sizeof(tilemap));
	checksum = DoChecksum((byte far *)tilemap,sizeof(tilemap),checksum);
	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)actorat,sizeof(actorat));
	checksum = DoChecksum((byte far *)actorat,sizeof(actorat),checksum);

	CA_FarRead (file,(void far *)areaconnect,sizeof(areaconnect));
	CA_FarRead (file,(void far *)areabyplayer,sizeof(areabyplayer));



	InitActorList ();
	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)player,sizeof(*player));

	while (1)
	{
	 DiskFlopAnim(x,y);
		CA_FarRead (file,(void far *)&nullobj,sizeof(nullobj));
		if (nullobj.active == ac_badobject)
			break;
		GetNewActor ();
	 // don't copy over the links (next and prev, at the end)
		memcpy (new,&nullobj,sizeof(nullobj)-2*sizeof(objtype *));
	}



	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)&laststatobj,sizeof(laststatobj));
	checksum = DoChecksum((byte far *)&laststatobj,sizeof(laststatobj),checksum);
	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)statobjlist,sizeof(statobjlist));
	checksum = DoChecksum((byte far *)statobjlist,sizeof(statobjlist),checksum);

	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)doorposition,sizeof(doorposition));
	checksum = DoChecksum((byte far *)doorposition,sizeof(doorposition),checksum);
	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)doorobjlist,sizeof(doorobjlist));
	checksum = DoChecksum((byte far *)doorobjlist,sizeof(doorobjlist),checksum);

	DiskFlopAnim(x,y);
	CA_FarRead (file,(void far *)&pwallstate,sizeof(pwallstate));
	checksum = DoChecksum((byte far *)&pwallstate,sizeof(pwallstate),checksum);
	CA_FarRead (file,(void far *)&pwallx,sizeof(pwallx));
	checksum = DoChecksum((byte far *)&pwallx,sizeof(pwallx),checksum);
	CA_FarRead (file,(void far *)&pwally,sizeof(pwally));
	checksum = DoChecksum((byte far *)&pwally,sizeof(pwally),checksum);
	CA_FarRead (file,(void far *)&pwalldir,sizeof(pwalldir));
	checksum = DoChecksum((byte far *)&pwalldir,sizeof(pwalldir),checksum);
	CA_FarRead (file,(void far *)&pwallpos,sizeof(pwallpos));
	checksum = DoChecksum((byte far *)&pwallpos,sizeof(pwallpos),checksum);

	CA_FarRead (file,(void far *)&oldchecksum,sizeof(oldchecksum));

	if (oldchecksum != checksum)
	{
	 Message(STR_SAVECHT1"\n"
			 STR_SAVECHT2"\n"
			 STR_SAVECHT3"\n"
			 STR_SAVECHT4);

	 IN_ClearKeysDown();
	 IN_Ack();

	 gamestate.score = 0;
	 gamestate.lives = 1;
	 gamestate.weapon =
	   gamestate.chosenweapon =
	   gamestate.bestweapon = wp_pistol;
	 gamestate.ammo = 8;
	}

	return true;
}

//===========================================================================

/*
==========================
=
= ShutdownId
=
= Shuts down all ID_?? managers
=
==========================
*/

void ShutdownId (void)
{
	US_Shutdown ();
	SD_Shutdown ();
	PM_Shutdown ();
	IN_Shutdown ();
	VW_Shutdown ();
	CA_Shutdown ();
	MM_Shutdown ();
}


//===========================================================================

/*
==================
=
= BuildTables
=
= Calculates:
=
= scale                 projection constant
= sintable/costable     overlapping fractional tables
=
==================
*/

const   float   radtoint = (float)FINEANGLES/2/PI;

void BuildTables (void)
{
  int           i;
  float         angle,anglestep;
  double        tang;
  fixed         value;


//
// calculate fine tangents
//

	for (i=0;i<FINEANGLES/8;i++)
	{
		tang = tan( (i+0.5)/radtoint);
		finetangent[i] = tang*TILEGLOBAL;
		finetangent[FINEANGLES/4-1-i] = 1/tang*TILEGLOBAL;
	}

//
// costable overlays sintable with a quarter phase shift
// ANGLES is assumed to be divisable by four
//
// The low word of the value is the fraction, the high bit is the sign bit,
// bits 16-30 should be 0
//

  angle = 0;
  anglestep = PI/2/ANGLEQUAD;
  for (i=0;i<=ANGLEQUAD;i++)
  {
	value=GLOBAL1*sin(angle);
	sintable[i]=
	  sintable[i+ANGLES]=
	  sintable[ANGLES/2-i] = value;
	sintable[ANGLES-i]=
	  sintable[ANGLES/2+i] = value | 0x80000000l;
	angle += anglestep;
  }

}

//===========================================================================


/*
====================
=
= CalcProjection
=
= Uses focallength
=
====================
*/

void CalcProjection (long focal)
{
	int             i;
	long            intang;
	float   angle;
	double  tang;
	double  planedist;
	double  globinhalf;
	int             halfview;
	double  halfangle,facedist;


	focallength = focal;
	facedist = focal+MINDIST;
	halfview = viewheight;                                  // half a 4:3 view in pixels
	// (a widescreen view is wider than twice its height: the same scale,
	// more angle)

//
// calculate scale value for vertical height calculations
// and sprite x calculations
//
	scale = halfview*facedist/(VIEWGLOBAL/2);

//
// divide heightnumerator by a posts distance to get the posts height for
// the heightbuffer.  The pixel height is height>>2
//
	heightnumerator = (TILEGLOBAL*scale)>>6;
	minheightdiv = heightnumerator/0x7fff +1;

//
// calculate the angle offset from view angle of each pixel's ray
//

	for (i=0;i<viewwidth/2;i++)
	{
	// start 1/2 pixel over, so viewangle bisects two middle pixels
		tang = (long)i*VIEWGLOBAL/(2*halfview)/facedist;
		angle = atan(tang);
		intang = angle*radtoint;
		pixelangle[viewwidth/2-1-i] = intang;
		pixelangle[viewwidth/2+i] = -intang;
	}

//
// if a point's abs(y/x) is greater than maxslope, the point is outside
// the view area
//
	maxslope = finetangent[pixelangle[0]];
	maxslope >>= 8;
}



//===========================================================================

/*
===================
=
= SetupWalls
=
= Map tile values to scaled pics
=
===================
*/

void SetupWalls (void)
{
	int     i;

	for (i=1;i<MAXWALLTILES;i++)
	{
		horizwall[i]=(i-1)*2;
		vertwall[i]=(i-1)*2+1;
	}
}

//===========================================================================

/*
==========================
=
= SignonScreen
=
==========================
*/

void SignonScreen (void)                        // VGA version
{

	VL_SetVGAPlaneMode ();
	VL_TestPaletteSet ();
	VL_SetPalette (gamepal);

	if (!virtualreality)
	{
		VW_SetScreen(0x8000,0);
		VL_MungePic (introscn,320,200);
		VL_MemToScreen (introscn,320,200,0,0);
		VW_SetScreen(0,0);
	}

//
// (the 16 bit version gave the memory of the linked in signon screen to
// the memory manager here)
//
}


/*
==========================
=
= FinishSignon
=
==========================
*/

void FinishSignon (void)
{

#ifndef SPEAR
	VW_Bar (0,189,300,11,(vlinear ? *VL_UIPixel (0,0) : *VGAMEM));
	WindowX = 0;
	WindowW = 320;
	PrintY = 190;

	#ifndef JAPAN
	SETFONTCOLOR(14,4);

	#ifdef SPANISH
	US_CPrint ("Oprima una tecla");
	#else
	US_CPrint ("Press a key");
	#endif

	#endif

	if (!NoWait && !StartArgs ())
		IN_Ack ();

	#ifndef JAPAN
	VW_Bar (0,189,300,11,(vlinear ? *VL_UIPixel (0,0) : *VGAMEM));

	PrintY = 190;
	SETFONTCOLOR(10,4);

	#ifdef SPANISH
	US_CPrint ("pensando...");
	#else
	US_CPrint ("Working...");
	#endif

	#endif

	SETFONTCOLOR(0,15);
#else
	if (!NoWait)
		VW_WaitVBL(3*70);
#endif
}

//===========================================================================

/*
=================
=
= MS_CheckParm
=
=================
*/

boolean MS_CheckParm (char far *check)
{
	int             i;
	char    *parm;

	for (i = 1;i<_argc;i++)
	{
		parm = _argv[i];

		while ( !isalpha(*parm) )       // skip - / \ etc.. in front of parm
			if (!*parm++)
				break;                          // hit end of string without an alphanum

		if ( !_fstricmp(check,parm) )
			return true;
	}

	return false;
}

//===========================================================================

/*
=====================
=
= InitDigiMap
=
=====================
*/

static  int     wolfdigimap[] =
		{
			// These first sounds are in the upload version
#ifndef SPEAR
			HALTSND,                0,
			DOGBARKSND,             1,
			CLOSEDOORSND,           2,
			OPENDOORSND,            3,
			ATKMACHINEGUNSND,       4,
			ATKPISTOLSND,           5,
			ATKGATLINGSND,          6,
			SCHUTZADSND,            7,
			GUTENTAGSND,            8,
			MUTTISND,               9,
			BOSSFIRESND,            10,
			SSFIRESND,              11,
			DEATHSCREAM1SND,        12,
			DEATHSCREAM2SND,        13,
			DEATHSCREAM3SND,        13,
			TAKEDAMAGESND,          14,
			PUSHWALLSND,            15,

			LEBENSND,               20,
			NAZIFIRESND,            21,
			SLURPIESND,             22,

			YEAHSND,				32,

#ifndef UPLOAD
			// These are in all other episodes
			DOGDEATHSND,            16,
			AHHHGSND,               17,
			DIESND,                 18,
			EVASND,                 19,

			TOT_HUNDSND,            23,
			MEINGOTTSND,            24,
			SCHABBSHASND,           25,
			HITLERHASND,            26,
			SPIONSND,               27,
			NEINSOVASSND,           28,
			DOGATTACKSND,           29,
			LEVELDONESND,           30,
			MECHSTEPSND,			31,

			SCHEISTSND,				33,
			DEATHSCREAM4SND,		34,		// AIIEEE
			DEATHSCREAM5SND,		35,		// DEE-DEE
			DONNERSND,				36,		// EPISODE 4 BOSS DIE
			EINESND,				37,		// EPISODE 4 BOSS SIGHTING
			ERLAUBENSND,			38,		// EPISODE 6 BOSS SIGHTING
			DEATHSCREAM6SND,		39,		// FART
			DEATHSCREAM7SND,		40,		// GASP
			DEATHSCREAM8SND,		41,		// GUH-BOY!
			DEATHSCREAM9SND,		42,		// AH GEEZ!
			KEINSND,				43,		// EPISODE 5 BOSS SIGHTING
			MEINSND,				44,		// EPISODE 6 BOSS DIE
			ROSESND,				45,		// EPISODE 5 BOSS DIE

#endif
#else
//
// SPEAR OF DESTINY DIGISOUNDS
//
			HALTSND,                0,
			CLOSEDOORSND,           2,
			OPENDOORSND,            3,
			ATKMACHINEGUNSND,       4,
			ATKPISTOLSND,           5,
			ATKGATLINGSND,          6,
			SCHUTZADSND,            7,
			BOSSFIRESND,            8,
			SSFIRESND,              9,
			DEATHSCREAM1SND,        10,
			DEATHSCREAM2SND,        11,
			TAKEDAMAGESND,          12,
			PUSHWALLSND,            13,
			AHHHGSND,               15,
			LEBENSND,               16,
			NAZIFIRESND,            17,
			SLURPIESND,             18,
			LEVELDONESND,           22,
			DEATHSCREAM4SND,		23,		// AIIEEE
			DEATHSCREAM3SND,        23,		// DOUBLY-MAPPED!!!
			DEATHSCREAM5SND,		24,		// DEE-DEE
			DEATHSCREAM6SND,		25,		// FART
			DEATHSCREAM7SND,		26,		// GASP
			DEATHSCREAM8SND,		27,		// GUH-BOY!
			DEATHSCREAM9SND,		28,		// AH GEEZ!
			GETGATLINGSND,			38,		// Got Gat replacement

#ifndef SPEARDEMO
			DOGBARKSND,             1,
			DOGDEATHSND,            14,
			SPIONSND,               19,
			NEINSOVASSND,           20,
			DOGATTACKSND,           21,
			TRANSSIGHTSND,			29,		// Trans Sight
			TRANSDEATHSND,			30,		// Trans Death
			WILHELMSIGHTSND,		31,		// Wilhelm Sight
			WILHELMDEATHSND,		32,		// Wilhelm Death
			UBERDEATHSND,			33,		// Uber Death
			KNIGHTSIGHTSND,			34,		// Death Knight Sight
			KNIGHTDEATHSND,			35,		// Death Knight Death
			ANGELSIGHTSND,			36,		// Angel Sight
			ANGELDEATHSND,			37,		// Angel Death
			GETSPEARSND,			39,		// Got Spear replacement
#endif
#endif
			LASTSOUND
		};


void InitDigiMap (void)
{
	int                     *map;

	for (map = wolfdigimap;*map != LASTSOUND;map += 2)
		DigiMap[map[0]] = map[1];


}


#ifndef SPEAR
CP_iteminfo	MusicItems={CTL_X,CTL_Y,6,0,32};
CP_itemtype far MusicMenu[]=
	{
		{1,"Get Them!",0},
		{1,"Searching",0},
		{1,"P.O.W.",0},
		{1,"Suspense",0},
		{1,"War March",0},
		{1,"Around The Corner!",0},

		{1,"Nazi Anthem",0},
		{1,"Lurking...",0},
		{1,"Going After Hitler",0},
		{1,"Pounding Headache",0},
		{1,"Into the Dungeons",0},
		{1,"Ultimate Conquest",0},

		{1,"Kill the S.O.B.",0},
		{1,"The Nazi Rap",0},
		{1,"Twelfth Hour",0},
		{1,"Zero Hour",0},
		{1,"Ultimate Conquest",0},
		{1,"Wolfpack",0}
	};
#else
CP_iteminfo MusicItems={CTL_X,CTL_Y-20,9,0,32};
CP_itemtype far MusicMenu[]=
   {
		{1,"Funky Colonel Bill",0},
		{1,"Death To The Nazis",0},
		{1,"Tiptoeing Around",0},
		{1,"Is This THE END?",0},
		{1,"Evil Incarnate",0},
		{1,"Jazzin' Them Nazis",0},
		{1,"Puttin' It To The Enemy",0},
		{1,"The SS Gonna Get You",0},
		{1,"Towering Above",0}
	};
#endif

#ifndef SPEARDEMO
void DoJukebox(void)
{
	int which,lastsong=-1;
	unsigned start,songs[]=
		{
#ifndef SPEAR
			GETTHEM_MUS,
			SEARCHN_MUS,
			POW_MUS,
			SUSPENSE_MUS,
			WARMARCH_MUS,
			CORNER_MUS,

			NAZI_OMI_MUS,
			PREGNANT_MUS,
			GOINGAFT_MUS,
			HEADACHE_MUS,
			DUNGEON_MUS,
			ULTIMATE_MUS,

			INTROCW3_MUS,
			NAZI_RAP_MUS,
			TWELFTH_MUS,
			ZEROHOUR_MUS,
			ULTIMATE_MUS,
			PACMAN_MUS
#else
			XFUNKIE_MUS,             // 0
			XDEATH_MUS,              // 2
			XTIPTOE_MUS,             // 4
			XTHEEND_MUS,             // 7
			XEVIL_MUS,               // 17
			XJAZNAZI_MUS,            // 18
			XPUTIT_MUS,              // 21
			XGETYOU_MUS,             // 22
			XTOWER2_MUS              // 23
#endif
		};
	struct dostime_t time;



	IN_ClearKeysDown();
	if (!AdLibPresent && !SoundBlasterPresent)
		return;


	MenuFadeOut();

#ifndef SPEAR
#ifndef UPLOAD
	_dos_gettime(&time);
	start = (time.hsecond%3)*6;
#else
	start = 0;
#endif
#else
	start = 0;
#endif


	CA_CacheGrChunk (STARTFONT+1);
#ifdef SPEAR
	CacheLump (BACKDROP_LUMP_START,BACKDROP_LUMP_END);
#else
	CacheLump (CONTROLS_LUMP_START,CONTROLS_LUMP_END);
#endif
	CA_LoadAllSounds ();

	fontnumber=1;
	ClearMScreen ();
	VWB_DrawPic(112,184,C_MOUSELBACKPIC);
	DrawStripes (10);
	SETFONTCOLOR (TEXTCOLOR,BKGDCOLOR);

#ifndef SPEAR
	DrawWindow (CTL_X-2,CTL_Y-6,280,13*7,BKGDCOLOR);
#else
	DrawWindow (CTL_X-2,CTL_Y-26,280,13*10,BKGDCOLOR);
#endif

	DrawMenu (&MusicItems,&MusicMenu[start]);

	SETFONTCOLOR (READHCOLOR,BKGDCOLOR);
	PrintY=15;
	WindowX = 0;
	WindowY = 320;
	US_CPrint ("Robert's Jukebox");

	SETFONTCOLOR (TEXTCOLOR,BKGDCOLOR);
	VW_UpdateScreen();
	MenuFadeIn();

	do
	{
		which = HandleMenu(&MusicItems,&MusicMenu[start],NULL);
		if (which>=0)
		{
			if (lastsong >= 0)
				MusicMenu[start+lastsong].active = 1;

			StartCPMusic(songs[start + which]);
			MusicMenu[start+which].active = 2;
			DrawMenu (&MusicItems,&MusicMenu[start]);
			VW_UpdateScreen();
			lastsong = which;
		}
	} while(which>=0);

	MenuFadeOut();
	IN_ClearKeysDown();
#ifdef SPEAR
	UnCacheLump (BACKDROP_LUMP_START,BACKDROP_LUMP_END);
#else
	UnCacheLump (CONTROLS_LUMP_START,CONTROLS_LUMP_END);
#endif
}
#endif


/*
==========================
=
= InitGame
=
= Load a few things right away
=
==========================
*/

void InitGame (void)
{
	int                     i,x,y;
	unsigned        *blockstart;

	if (MS_CheckParm ("virtual"))
		virtualreality = true;
	else
		virtualreality = false;

	MM_Startup ();                  // so the signon screen can be freed
	DOS32_Mark ("MM_Startup");

	SignonScreen ();
	screenloc[0] = PAGE1START;		// the page size is known now (widescreen)
	screenloc[1] = PAGE2START;
	screenloc[2] = PAGE3START;
	freelatch = FREESTART;
	DOS32_Mark ("SignonScreen");

	VW_Startup ();
	DOS32_Mark ("VW_Startup");
	IN_Startup ();
	DOS32_Mark ("IN_Startup");
	PM_Startup ();
	DOS32_Mark ("PM_Startup");
	PM_UnlockMainMem ();
	SD_Startup ();
	DOS32_Mark ("SD_Startup");
#ifndef JAPAN
	if (GUSPresent)			// the menu names what's really playing
	{
		extern CP_itemtype far SndMenu[];
		strcpy (SndMenu[2].string,"Gravis UltraSound");
		strcpy (SndMenu[7].string,"Gravis UltraSound");
		strcpy (SndMenu[11].string,"Gravis UltraSound");
	}
#endif
	CA_Startup ();
	DOS32_Mark ("CA_Startup");
	US_Startup ();
	DOS32_Mark ("US_Startup");


#ifndef SPEAR
	if (mminfo.mainmem < 235000L)
#else
	if (mminfo.mainmem < 257000L && !MS_CheckParm("debugmode"))
#endif
	{
		memptr screen;

		CA_CacheGrChunk (ERRORSCREEN);
		screen = grsegs[ERRORSCREEN];
		ShutdownId();
		dosmemput ((byte *)screen+7+7*160,17*160,0xb8000);
		gotoxy (1,23);
		exit(1);
	}


//
// build some tables
//
	InitDigiMap ();

	for (i=0;i<MAPSIZE;i++)
	{
		nearmapylookup[i] = &tilemap[0][0]+MAPSIZE*i;
		farmapylookup[i] = i*64;
	}

	for (i=0;i<PORTTILESHIGH;i++)
		uwidthtable[i] = UPDATEWIDE*i;

	blockstart = &blockstarts[0];
	for (y=0;y<UPDATEHIGH;y++)
		for (x=0;x<UPDATEWIDE;x++)
			*blockstart++ = SCREENWIDTH*16*y+x*TILEWIDTH + vluix/4;

	updateptr = &update[0];

	bufferofs = 0;
	displayofs = 0;
	ReadConfig ();
	DOS32_Mark ("ReadConfig");


//
// HOLDING DOWN 'M' KEY?
//
#ifndef SPEARDEMO
	if (Keyboard[sc_M])
	  DoJukebox();
	else
#endif
//
// draw intro screen stuff
//
	if (!virtualreality)
		IntroScreen ();

//
// load in and lock down some basic chunks
//

	CA_CacheGrChunk(STARTFONT);
	MM_SetLock (&grsegs[STARTFONT],true);

	LoadLatchMem ();
	DOS32_Mark ("LoadLatchMem");
	BuildTables ();          // trig tables
	SetupWalls ();
	DOS32_Mark ("SetupWalls");

#if 0
{
int temp,i;
temp = viewsize;
	profilehandle = open("SCALERS.TXT", O_CREAT | O_WRONLY | O_TEXT);
for (i=1;i<20;i++)
	NewViewSize(i);
viewsize = temp;
close(profilehandle);
}
#endif

	NewViewSize (viewsize);
	DOS32_Mark ("NewViewSize");


//
// initialize variables
//
	InitRedShifts ();
	DOS32_Mark ("InitRedShifts");
	DOS32_WriteMarks ();
	if (!virtualreality)
		FinishSignon();

	displayofs = PAGE1START;
	bufferofs = PAGE2START;

	if (virtualreality)
	{
		__dpmi_regs	r;

		NoWait = true;
		memset (&r,0,sizeof(r));
		__dpmi_int (0x60,&r);
	}
}

//===========================================================================

/*
==========================
=
= SetViewSize
=
==========================
*/

boolean SetViewSize (unsigned width, unsigned height)
{
	viewwidth = width&~15;                  // must be divisable by 16
	viewheight = height&~1;                 // must be even
	centerx = viewwidth/2-1;
	shootdelta = viewheight/5;				// viewwidth/10 of a 4:3 view
	screenofs = ((200-STATUSLINES-viewheight)/2*SCREENWIDTH+(scrwidth-viewwidth)/8);

//
// calculate trace angles and projection constants
//
	CalcProjection (FOCALLENGTH);

//
// build all needed compiled scalers
//
//	MM_BombOnError (false);
	SetupScaling (viewheight*3);			// viewwidth*1.5 of a 4:3 view
#if 0
	MM_BombOnError (true);
	if (mmerror)
	{
		Quit ("Can't build scalers!");
		mmerror = false;
		return false;
	}
#endif
	return true;
}


/*
==========================
=
= ViewWidthFor
=
= The view's width for a view size: 16 pixels a step, 320 at 20; in
= widescreen as much wider as the screen is (all of it at 20)
=
==========================
*/

int ViewWidthFor (int size)
{
	if (scrwidth == 320)
		return size*16;
	return ((long)size*scrwidth/20) & ~15;
}

void ShowViewSize (int width)
{
	int     oldwidth,oldheight;

	oldwidth = viewwidth;
	oldheight = viewheight;

	viewwidth = ViewWidthFor (width);
	viewheight = width*16*HEIGHTRATIO;
	DrawPlayBorder ();
	if (vlinear)		// it went past the update blocks: show all of it
		VW_ScreenToScreen (bufferofs,displayofs,screenbwide,200-STATUSLINES);

	viewheight = oldheight;
	viewwidth = oldwidth;
}


void NewViewSize (int width)
{
	CA_UpLevel ();
	MM_SortMem ();
	viewsize = width;
	SetViewSize (ViewWidthFor (width),width*16*HEIGHTRATIO);
	CA_DownLevel ();
}



//===========================================================================

/*
==========================
=
= Quit
=
==========================
*/

void Quit (char *error)
{
	unsigned        finscreen;
	memptr	screen;
	extern	int		grhandle;

	GameLog (error && *error ? "Quit: %s" : "Quit%s",error ? error : "");
	if (virtualreality)
	{
		__dpmi_regs	r;

		memset (&r,0,sizeof(r));
		__dpmi_int (0x61,&r);
	}

	ClearMemory ();
	screen = NULL;
	if (!error || !*error)
	{
	 #ifndef JAPAN
	 if (grhandle > 0)
	 {
		CA_CacheGrChunk (ORDERSCREEN);
		screen = grsegs[ORDERSCREEN];
	 }
	 #endif
	 WriteConfig ();
	}
	else if (grhandle > 0)			// (not if the graphics file isn't open yet)
	{
	 CA_CacheGrChunk (ERRORSCREEN);
	 screen = grsegs[ERRORSCREEN];
	}

	ShutdownId ();

#ifdef SYS_SDL
	if (error && *error)
		SYS_ErrorBox (error);		// (Windows: there's no terminal)
#endif
	if (error && *error)
	{
	  if (!screen)
	  {
		printf ("%s\n",error);
		exit(1);
	  }
	  dosmemput ((byte *)screen+7,7*160,0xb8000);
	  gotoxy (10,4);
	  puts(error);
	  gotoxy (1,8);
	  exit(1);
	}
	else
	if (!error || !(*error))
	{
		clrscr();
		#ifndef JAPAN
		if (screen)
			dosmemput ((byte *)screen+7,4000,0xb8000);
		gotoxy(1,24);
		#endif
//asm	mov	bh,0
//asm	mov	dh,23	// row
//asm	mov	dl,0	// collumn
//asm	mov ah,2
//asm	int	0x10
	}

	exit(0);
}

//===========================================================================



/*
=====================
=
= DemoLoop
=
=====================
*/

static  char *ParmStrings[] = {"baby","easy","normal","hard",""};

void    DemoLoop (void)
{
	static int LastDemo;
	int     i,level;
	long nsize;
	memptr	nullblock;

	if (netgame)
		NetGameLoop ();

//
// check for launch from ted
//
	if (tedlevel)
	{
		NoWait = true;
		NewGame(1,0);

		for (i = 1;i < _argc;i++)
		{
			if ( (level = US_CheckParm(_argv[i],ParmStrings)) != -1)
			{
			 gamestate.difficulty=level;
			 break;
			}
		}

#ifndef SPEAR
		gamestate.episode = tedlevelnum/10;
		gamestate.mapon = tedlevelnum%10;
#else
		gamestate.episode = 0;
		gamestate.mapon = tedlevelnum;
#endif
		GameLoop();
		Quit (NULL);
	}

//
// SETUP's single player game: -episode, -level, -skill
//
	if (!netgame && StartArgs ())
	{
		char	*v;
		int		episode = 0,level = 0,skill = gd_medium;

		if ((v = ArgValue ("skill")) != NULL)
		{
			if (isdigit (*v))
				skill = atoi (v);
			else if ((level = US_CheckParm (v,ParmStrings)) != -1)
				skill = level;
			level = 0;
		}
		if (skill < gd_baby || skill > gd_hard)
			skill = gd_medium;
#ifndef SPEAR
		if ((v = ArgValue ("episode")) != NULL)
			episode = atoi (v) - 1;
		if (episode < 0 || episode > 5)
			episode = 0;
		if ((v = ArgValue ("level")) != NULL)
			level = atoi (v) - 1;
		if (level < 0 || level > 9)
			level = 0;
		if (!mapheaderseg[episode*10+level])
			episode = level = 0;		// (not in this data: the shareware)
#else
		if ((v = ArgValue ("level")) != NULL)
			level = atoi (v) - 1;
		if (level < 0 || level >= NUMMAPS || !mapheaderseg[level])
			level = 0;
#endif
		GameLog ("Single player: episode %d, level %d, skill %d (from the command line)",
			episode+1,level+1,skill);

		NewGame (skill,episode);
		gamestate.mapon = level;
		GameLoop ();
		VW_FadeOut ();
	}


//
// main game cycle
//


//	nsize = (long)40*1024;
//	MM_GetPtr(&nullblock,nsize);

#ifndef DEMOTEST

	#ifndef UPLOAD

		#ifndef GOODTIMES
		#ifndef SPEAR
		#ifndef JAPAN
		if (!NoWait)
			NonShareware();
		#endif
		#else

			#ifndef GOODTIMES
			#ifndef SPEARDEMO
			CopyProtection();
			#endif
			#endif

		#endif
		#endif
	#endif

	StartCPMusic(INTROSONG);

#ifndef JAPAN
	if (!NoWait)
		PG13 ();
#endif

#endif

	while (1)
	{
		while (!NoWait)
		{
//
// title page
//
			MM_SortMem ();
#ifndef DEMOTEST

#ifdef SPEAR
			CA_CacheGrChunk (TITLEPALETTE);

			CA_CacheGrChunk (TITLE1PIC);
			VWB_DrawPic (0,0,TITLE1PIC);
			UNCACHEGRCHUNK (TITLE1PIC);

			CA_CacheGrChunk (TITLE2PIC);
			VWB_DrawPic (0,80,TITLE2PIC);
			UNCACHEGRCHUNK (TITLE2PIC);
			VW_UpdateScreen ();
			VL_FadeIn(0,255,grsegs[TITLEPALETTE],30);

			UNCACHEGRCHUNK (TITLEPALETTE);
#else
			CA_CacheScreen (TITLEPIC);
			VW_UpdateScreen ();
			VW_FadeIn();
#endif
			if (IN_UserInput(TickBase*15))
				break;
			VW_FadeOut();
//
// credits page
//
			CA_CacheScreen (CREDITSPIC);
			VW_UpdateScreen();
			VW_FadeIn ();
			if (IN_UserInput(TickBase*10))
				break;
			VW_FadeOut ();
//
// high scores
//
			DrawHighScores ();
			VW_UpdateScreen ();
			VW_FadeIn ();

			if (IN_UserInput(TickBase*10))
				break;
#endif
//
// demo
//

			#ifndef SPEARDEMO
			PlayDemo (LastDemo++%4);
			#else
			PlayDemo (0);
			#endif

			if (playstate == ex_abort)
				break;
			StartCPMusic(INTROSONG);
		}

		VW_FadeOut ();

#ifndef SPEAR
		if (Keyboard[sc_Tab] && MS_CheckParm("goobers"))
#else
		if (Keyboard[sc_Tab] && MS_CheckParm("debugmode"))
#endif
			RecordDemo ();
		else
			US_ControlPanel (0);

		if (startgame || loadedgame)
		{
			GameLoop ();
			VW_FadeOut();
			StartCPMusic(INTROSONG);
		}
	}
}


//===========================================================================


/*
==========================
=
= main
=
==========================
*/

char    *nosprtxt[] = {"nospr",nil};

#ifdef SYS_SDL
int wolf_main (void)		// sys_linux.c's main() calls it
#else
int main (void)
#endif
{
	int     i;

	DOS32_Startup ();
	ShowHelp ();


#ifdef BETA
	//
	// THIS IS FOR BETA ONLY!
	//
	struct dosdate_t d;

	_dos_getdate(&d);
	if (d.year > YEAR ||
		(d.month >= MONTH && d.day >= DAY))
	{
	 printf("Sorry, BETA-TESTING is over. Thanks for you help.\n");
	 exit(1);
	}
#endif

	CheckForEpisodes();

	Patch386 ();

	NetStartup ();

	InitGame ();

	DemoLoop();

	Quit("Demo loop exited???");
	return 0;
}

