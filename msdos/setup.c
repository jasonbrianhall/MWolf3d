/*
 * SETUP.EXE / IPXSETUP.EXE for the DJGPP Wolfenstein 3-D
 *
 * Blue DOS screens like the setup programs of the time.  It edits the
 * CONFIG file the game reads (CONFIG.WL6, .WL1, .SOD or .SDM, whichever
 * data is in the current directory) and starts co-op and deathmatch
 * games over IPX.
 *
 *   setup            the menus
 *   ipxsetup         straight to the network game menu
 *   ipxsetup -nodes 3 -level 2 ...   no menu: runs the game with them
 *   ipxsetup -deathmatch ...         (a deathmatch, joined or started)
 *
 * The CONFIG layout is the original's: the high score table, then
 * 16-bit sound, control and view settings.
 *
 * The same program builds for Linux (linux/Makefile makes setup and
 * ipxsetup): the blue screens are drawn in the terminal (an 80x25 screen
 * in memory, as DOS had it, put on the terminal with ANSI codes), the
 * keys come from the terminal, and the game is wolf3d (or spear), looked
 * for next to this program, then in the current directory. And for
 * Windows (windows/Makefile): the same, in a console window, its keys
 * read with their scan codes.
 */

#if defined(__linux__) || defined(_WIN32)
#define HOSTED		// a terminal (Linux) or a console window (Windows), not DOS's screen
#endif

#include <stdio.h>
#include <time.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#include <ctype.h>
#include <unistd.h>
#ifdef HOSTED
#include <strings.h>
#include <errno.h>
#include <signal.h>
#include <dirent.h>
#include <limits.h>
#ifdef _WIN32
#include <windows.h>
#include <process.h>
#else
#include <termios.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#endif
#ifndef NAME_MAX
#define NAME_MAX	255
#endif
#define stricmp		strcasecmp
#define strnicmp	strncasecmp
static FILE *CaseFopen (const char *name, const char *mode);
#define fopen		CaseFopen
#else
#include <process.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/farptr.h>
#endif

/* ------------------------------------------------------------------ */
/* the CONFIG file                                                     */

#define MAXSCORES	7

#pragma pack(push,1)
typedef struct
{
	char			name[58];
	int32_t			score;
	uint16_t		completed,episode;
} highscore_t;

typedef struct
{
	highscore_t		scores[MAXSCORES];
	int16_t			sd,sm,sds;
	int16_t			mouseenabled,joystickenabled,joypadenabled;
	int16_t			joystickprogressive,joystickport;
	int16_t			dirscan[4];
	int16_t			buttonscan[8];
	int16_t			buttonmouse[4];
	int16_t			buttonjoy[4];
	int16_t			viewsize,mouseadjustment;
	int16_t			keystrafe;		// (ours, after id's: the left/right keys strafe)
	int16_t			midimusic;		// (ours: sm says AdLib, this General MIDI)
	int16_t			mididev;		// (ours, Linux: what plays the MIDI)
	int16_t			sfxvolume;		// (ours: 0-20, +1; 0: not there, so full)
	int16_t			musicvolume;
} config_t;
#define MAXVOLUME	20
#define OLDCFGSIZE	(offsetof (config_t,keystrafe))	// id's CONFIG, and ours before keystrafe
#pragma pack(pop)

static config_t	cfg;
static char		cfgname[16] = "CONFIG.WL6";
static char		gameexe[16] = "WOLF3D.EXE";
static char		dataext[4] = "WL6";
static int		episodes = 6,levels = 10;
static int		haveconfig;
static int		dirty;

static const highscore_t defscores[MAXSCORES] =
{
	{"id software-'92",10000,1,0},
	{"Adrian Carmack",10000,1,0},
	{"John Carmack",10000,1,0},
	{"Kevin Cloud",10000,1,0},
	{"Tom Hall",10000,1,0},
	{"John Romero",10000,1,0},
	{"Jay Wilbur",10000,1,0},
};

#ifdef HOSTED
/*
 * The data files can be in upper or lower case: a name that isn't there
 * as written is looked for whatever its case (in the current directory)
 */
static int FindCase (const char *name, char *out, int outlen)
{
	DIR		*d;
	struct dirent *e;

	if (access (name,F_OK) == 0)
	{
		snprintf (out,outlen,"%s",name);
		return 1;
	}
	if (strchr (name,'/') || !(d = opendir (".")))
		return 0;
	while ((e = readdir (d)) != NULL)
		if (!strcasecmp (e->d_name,name))
		{
			snprintf (out,outlen,"%s",e->d_name);
			closedir (d);
			return 1;
		}
	closedir (d);
	return 0;
}

#undef fopen
static FILE *CaseFopen (const char *name, const char *mode)
{
	char real[NAME_MAX+1];

	return fopen (FindCase (name,real,sizeof(real)) ? real : name,mode);
}
#define fopen		CaseFopen

static int Exists (const char *name)
{
	char real[NAME_MAX+1];

	return FindCase (name,real,sizeof(real)) && access (real,R_OK) == 0;
}

static char		gamepath[PATH_MAX];		// the game program, found
#else
static int Exists (const char *name)
{
	return access (name,R_OK) == 0;
}
#endif

static void FindGame (void)
{
	static const struct { const char *ext,*exe; int episodes,levels; } games[] =
	{
		{"WL6","WOLF3D.EXE",6,10},
		{"WL1","WOLF3D.EXE",1,10},
		{"SOD","SPEAR.EXE",1,21},
		{"SDM","SPEAR.EXE",1,2},
	};
	char	name[16];
	int		i;

	for (i=0;i<4;i++)
	{
		sprintf (name,"VSWAP.%s",games[i].ext);
		if (Exists (name))
			break;
	}
	if (i == 4)
		i = 0;
	strcpy (dataext,games[i].ext);
	strcpy (gameexe,games[i].exe);
#ifdef HOSTED
	{
		// wolf3d / spear: next to this program, or here
		char	dir[PATH_MAX],*slash;
		int		n;

		for (n=0;gameexe[n];n++)
			gameexe[n] = tolower (gameexe[n]);
#ifdef _WIN32
		n = GetModuleFileNameA (NULL,dir,sizeof(dir)-1);
		if (n > 0)
		{
			dir[n] = 0;
			slash = strrchr (dir,'\\');
			if (slash)
				*slash = 0;
			snprintf (gamepath,sizeof(gamepath),"%s\\%s",dir,gameexe);
		}
		if (n <= 0 || access (gamepath,0))
			snprintf (gamepath,sizeof(gamepath),"%s",gameexe);
#else
		gameexe[strlen (gameexe)-4] = 0;		// no .exe
		n = readlink ("/proc/self/exe",dir,sizeof(dir)-1);
		if (n > 0)
		{
			dir[n] = 0;
			slash = strrchr (dir,'/');
			if (slash)
				*slash = 0;
			snprintf (gamepath,sizeof(gamepath),"%s/%s",dir,gameexe);
		}
		if (n <= 0 || access (gamepath,X_OK))
			snprintf (gamepath,sizeof(gamepath),"./%s",gameexe);
#endif
	}
#endif
	sprintf (cfgname,"CONFIG.%s",dataext);
	episodes = games[i].episodes;
	levels = games[i].levels;
}

static void DefaultConfig (void)
{
	static const int16_t dirs[4] = {0x48,0x4d,0x50,0x4b};
	static const int16_t buttons[8] = {0x1d,0x38,0x36,0x39,0x02,0x03,0x04,0x05};
	static const int16_t mouse[4] = {0,1,3,-1};
	static const int16_t joy[4] = {0,1,3,2};

	memset (&cfg,0,sizeof(cfg));
	memcpy (cfg.scores,defscores,sizeof(defscores));
	cfg.sd = 2;							// AdLib
	cfg.sm = 1;							// AdLib
	cfg.sds = getenv ("BLASTER") || getenv ("ULTRASND") ? 3 : 0;
	cfg.mouseenabled = 1;
	memcpy (cfg.dirscan,dirs,sizeof(dirs));
	memcpy (cfg.buttonscan,buttons,sizeof(buttons));
	memcpy (cfg.buttonmouse,mouse,sizeof(mouse));
	memcpy (cfg.buttonjoy,joy,sizeof(joy));
	cfg.viewsize = 15;
	cfg.mouseadjustment = 5;
	cfg.sfxvolume = cfg.musicvolume = MAXVOLUME+1;
}

static void LoadConfig (void)
{
	FILE *f = fopen (cfgname,"rb");

	DefaultConfig ();
	haveconfig = 0;
	if (!f)
		return;
	if (fread (&cfg,1,sizeof(cfg),f) >= OLDCFGSIZE)	// (keystrafe stays 0 if it isn't there)
		haveconfig = 1;
	else
		DefaultConfig ();
	fclose (f);

	if (cfg.sd < 0 || cfg.sd > 2) cfg.sd = 1;
	if (cfg.sm < 0 || cfg.sm > 1) cfg.sm = 0;
	if (cfg.sds < 0 || cfg.sds > 4) cfg.sds = 0;
	if (cfg.viewsize < 4 || cfg.viewsize > 20) cfg.viewsize = 15;
	if (cfg.mouseadjustment < 0 || cfg.mouseadjustment > 20) cfg.mouseadjustment = 5;
	if (cfg.joystickport < 0 || cfg.joystickport > 1) cfg.joystickport = 0;
	if (cfg.keystrafe != 1) cfg.keystrafe = 0;
	if (cfg.midimusic != 1 || cfg.sm != 1) cfg.midimusic = 0;
	if (cfg.mididev < 0 || cfg.mididev > 2) cfg.mididev = 0;
	if (cfg.sfxvolume < 1 || cfg.sfxvolume > MAXVOLUME+1) cfg.sfxvolume = MAXVOLUME+1;
	if (cfg.musicvolume < 1 || cfg.musicvolume > MAXVOLUME+1) cfg.musicvolume = MAXVOLUME+1;
}

/* single player: SINGLE.CFG; the game starts at that level, and the debug
   keys (the original's cheats) can be let on */
static int		sp_episode = 1,sp_level = 1,sp_skill = 2,sp_debug;

static void LoadSingle (void)
{
	FILE *f = fopen ("SINGLE.CFG","r");

	if (f)
	{
		if (fscanf (f,"%d %d %d %d",&sp_episode,&sp_level,&sp_skill,&sp_debug) != 4)
			sp_debug = 0;
		fclose (f);
	}
	if (sp_episode < 1 || sp_episode > episodes) sp_episode = 1;
	if (sp_level < 1 || sp_level > levels) sp_level = 1;
	if (sp_skill < 0 || sp_skill > 3) sp_skill = 2;
	sp_debug = !!sp_debug;
}

static void SaveSingle (void)
{
	FILE *f = fopen ("SINGLE.CFG","w");

	if (f)
	{
		fprintf (f,"%d %d %d %d\n",sp_episode,sp_level,sp_skill,sp_debug);
		fclose (f);
	}
}

// the original's switch for the debug keys: Wolfenstein's and Spear's
static const char *DebugParm (void)
{
	return !strcmp (dataext,"SOD") || !strcmp (dataext,"SDM") ? "debugmode" : "goobers";
}

/* chat macros for co-op (Alt+1..Alt+0 while typing a message), CHATMACS.CFG */
#define MACROLEN	60
static char		macros[10][MACROLEN+1] =
{
	"Need ammo!","Need health!","Follow me!","Wait for me!","I've got the key.",
	"Found the exit!","Watch out, guards!","There's a secret here.","Yes.","No.",
};
static int		macrosdirty;

static void LoadMacros (void)
{
	FILE	*f = fopen ("CHATMACS.CFG","r");
	char	line[128];
	int		i,l;

	if (!f)
		return;
	for (i=0;i<10 && fgets (line,sizeof(line),f);i++)
	{
		l = strlen (line);
		while (l && (line[l-1] == '\n' || line[l-1] == '\r'))
			line[--l] = 0;
		strncpy (macros[i],line,MACROLEN);
		macros[i][MACROLEN] = 0;
	}
	fclose (f);
}

static void SaveMacros (void)
{
	FILE	*f;
	int		i;

	if (!macrosdirty)
		return;
	f = fopen ("CHATMACS.CFG","w");
	if (!f)
		return;
	for (i=0;i<10;i++)
		fprintf (f,"%s\n",macros[i]);
	fclose (f);
	macrosdirty = 0;
}

/* widescreen, kept in VIDEO.CFG (the game reads it; -widescreen works too) */
static int16_t	widescreen;
static char		vesaline[40];

static void LoadVideo (void)
{
	FILE	*f = fopen ("VIDEO.CFG","r");
	char	line[80];

	if (!f)
		return;
	while (fgets (line,sizeof(line),f))
	{
		if (!strnicmp (line,"widescreen=",11))
			widescreen = atoi (line+11) != 0;
		if (!strnicmp (line,"vesa=",5))
			strncpy (vesaline,line,sizeof(vesaline)-1);
	}
	fclose (f);
}

static void SaveVideo (void)
{
	FILE	*f = fopen ("VIDEO.CFG","w");

	if (!f)
		return;
	fprintf (f,"widescreen=%d\n",widescreen);
	if (vesaline[0])
		fputs (vesaline,f);
	fclose (f);
}

static int SaveConfig (void)
{
	FILE *f;

	SaveMacros ();
	SaveVideo ();
	f = fopen (cfgname,"wb");
	if (!f)
		return 0;
	fwrite (&cfg,1,sizeof(cfg),f);
	fclose (f);
	dirty = 0;
	haveconfig = 1;
	return 1;
}

/* network game settings, kept in WOLFNET.CFG; the player's name in
   NAME.CFG (the game reads it too) */
#define NAMELEN		15
static int		net_nodes = 2,net_episode = 1,net_level = 1,net_skill = 2,net_ff = 1,net_dm;
static int		net_monsters;					// deathmatch: the enemies too
static int		net_timelimit = 30;				// deathmatch: minutes a level (0: no limit)
static char		net_name[MACROLEN+1],oldname[MACROLEN+1];
static char		net_connect[MACROLEN+1];		// Linux: -connect (host[:port])
static int		net_ipx;						// Linux: 0 UDP, 1 -ipxnet, 2 -ipxserver, 3 -tcp, 4 -tcpserver

#define NUMTIMES	9
static const char *timenames[NUMTIMES] =
	{"No limit","5 minutes","10 minutes","15 minutes","20 minutes","30 minutes",
	"45 minutes","60 minutes","90 minutes"};
static const int timeminutes[NUMTIMES] = {0,5,10,15,20,30,45,60,90};
static int		net_time = 5;					// timenames[]: 30 minutes

#define NUMFRAGS	9
static const char *fragnames[NUMFRAGS] =
	{"No limit","5 frags","10 frags","15 frags","20 frags","25 frags","30 frags",
	"50 frags","100 frags"};
static const int fragcounts[NUMFRAGS] = {0,5,10,15,20,25,30,50,100};
static int		net_fraglimit = 20;
static int		net_bots;						// deathmatch: -bots N
static int		net_botskill = 1;				// -botskill 0-3
static int		net_food;						// co-op: seconds (-foodrespawn; 0: never)
static int		net_itemsecs = 30;				// deathmatch: seconds (-itemrespawn; 0: never)
static const char *botskillnames[] = {"Easy","Normal","Hard","Vicious"};
static int		net_frags = 4;					// fragnames[]: 20

static void LoadNet (void)
{
	FILE *f = fopen ("NAME.CFG","r");

	if (f)
	{
		if (fgets (net_name,sizeof(net_name),f))
			net_name[strcspn (net_name,"\r\n")] = 0;
		net_name[NAMELEN] = 0;
		fclose (f);
	}
	strcpy (oldname,net_name);

	f = fopen ("WOLFNET.CFG","r");
	if (!f)
		return;
	fscanf (f,"%d %d %d %d %d %d",&net_nodes,&net_episode,&net_level,&net_skill,&net_ff,&net_dm);
	if (fscanf (f," monsters=%d",&net_monsters) != 1)
		net_monsters = 0;
	if (fscanf (f," ipx=%d",&net_ipx) != 1 || net_ipx < 0 || net_ipx > 4)
		net_ipx = 0;
	if (fscanf (f," connect=%60s",net_connect) != 1)
		net_connect[0] = 0;
	if (!strcmp (net_connect,"-"))
		net_connect[0] = 0;
	if (fscanf (f," timelimit=%d",&net_timelimit) != 1 || net_timelimit < 0 || net_timelimit > 999)
		net_timelimit = 30;
	if (fscanf (f," fraglimit=%d",&net_fraglimit) != 1 || net_fraglimit < 0 || net_fraglimit > 999)
		net_fraglimit = 20;
	if (fscanf (f," bots=%d",&net_bots) != 1 || net_bots < 0 || net_bots > 14)
		net_bots = 0;
	if (fscanf (f," botskill=%d",&net_botskill) != 1 || net_botskill < 0 || net_botskill > 3)
		net_botskill = 1;
	if (fscanf (f," foodrespawn=%d",&net_food) != 1 || net_food < 0 || net_food > 255)
		net_food = 0;
	if (net_food >= 1 && net_food <= 3)
		net_food = net_food*30 + (net_food == 3 ? 30 : 0);	// (older setups kept a choice: 30, 60, 2 min)
	if (fscanf (f," itemrespawn=%d",&net_itemsecs) != 1 || net_itemsecs < 0 || net_itemsecs > 300)
		net_itemsecs = 30;
	fclose (f);
	if (net_nodes < 2 || net_nodes > 4) net_nodes = 2;
	if (net_episode < 1 || net_episode > episodes) net_episode = 1;
	if (net_level < 1 || net_level > levels) net_level = 1;
	if (net_skill < 0 || net_skill > 3) net_skill = 2;
	net_ff = !!net_ff;
	net_dm = !!net_dm;
	for (net_time=0;net_time<NUMTIMES-1 && timeminutes[net_time] < net_timelimit;net_time++)
		;
	for (net_frags=0;net_frags<NUMFRAGS-1 && fragcounts[net_frags] < net_fraglimit;net_frags++)
		;
}

static void SaveNet (void)
{
	if (net_time >= 0 && net_time < NUMTIMES)
		net_timelimit = timeminutes[net_time];
	if (net_frags >= 0 && net_frags < NUMFRAGS)
		net_fraglimit = fragcounts[net_frags];

	FILE *f = fopen ("WOLFNET.CFG","w");

	if (f)
	{
		fprintf (f,"%d %d %d %d %d %d\n",net_nodes,net_episode,net_level,net_skill,net_ff,net_dm);
		fprintf (f,"monsters=%d\n",net_monsters);
		fprintf (f,"ipx=%d\n",net_ipx);
		fprintf (f,"connect=%s\n",net_connect[0] ? net_connect : "-");
		fprintf (f,"timelimit=%d\n",net_timelimit);
		fprintf (f,"fraglimit=%d\n",net_fraglimit);
		fprintf (f,"bots=%d\n",net_bots);
		fprintf (f,"botskill=%d\n",net_botskill);
		fprintf (f,"foodrespawn=%d\n",net_food);
		fprintf (f,"itemrespawn=%d\n",net_itemsecs);
		fclose (f);
	}
	if (strcmp (net_name,oldname) && (f = fopen ("NAME.CFG","w")) != NULL)
	{
		fprintf (f,"%s\n",net_name);
		fclose (f);
		strcpy (oldname,net_name);
	}
}

/* ------------------------------------------------------------------ */
/* the screen                                                          */

#define TEXTMEM		0xb8000
#define BLUE		0x1f			// white on blue
#define DIM			0x17			// grey on blue
#define HILITE		0x70			// black on grey
#define TITLE		0x30			// black on cyan
#define YELLOW		0x1e
#define BOX			0x1b			// cyan on blue

#ifdef HOSTED
/*
 * The terminal: the screen is kept as DOS kept it (character, attribute)
 * and what changed is drawn before every wait for a key
 */
static uint16_t	screen[25*80],shown[25*80];
static int		termon,cursoron;
#ifdef _WIN32
static HANDLE	conin,conout;
static DWORD	oldinmode,oldoutmode;
static UINT		oldcp;
#else
static struct termios oldterm;
#endif

static void Poke (int x, int y, int ch, int attr)
{
	if (x >= 0 && x < 80 && y >= 0 && y < 25)
		screen[y*80+x] = (ch & 0xff) | (attr << 8);
}

// code page 437, as UTF-8
static const char *cp437[256] =
{
	" ","\xe2\x98\xba","\xe2\x98\xbb","\xe2\x99\xa5","\xe2\x99\xa6","\xe2\x99\xa3","\xe2\x99\xa0","\xe2\x80\xa2","\xe2\x97\x98","\xe2\x97\x8b","\xe2\x97\x99","\xe2\x99\x82","\xe2\x99\x80","\xe2\x99\xaa","\xe2\x99\xab","\xe2\x98\xbc",
	"\xe2\x96\xba","\xe2\x97\x84","\xe2\x86\x95","\xe2\x80\xbc","\xc2\xb6","\xc2\xa7","\xe2\x96\xac","\xe2\x86\xa8","\xe2\x86\x91","\xe2\x86\x93","\xe2\x86\x92","\xe2\x86\x90","\xe2\x88\x9f","\xe2\x86\x94","\xe2\x96\xb2","\xe2\x96\xbc",
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"\xe2\x8c\x82",
	"\xc3\x87","\xc3\xbc","\xc3\xa9","\xc3\xa2","\xc3\xa4","\xc3\xa0","\xc3\xa5","\xc3\xa7","\xc3\xaa","\xc3\xab","\xc3\xa8","\xc3\xaf","\xc3\xae","\xc3\xac","\xc3\x84","\xc3\x85",
	"\xc3\x89","\xc3\xa6","\xc3\x86","\xc3\xb4","\xc3\xb6","\xc3\xb2","\xc3\xbb","\xc3\xb9","\xc3\xbf","\xc3\x96","\xc3\x9c","\xc2\xa2","\xc2\xa3","\xc2\xa5","\xe2\x82\xa7","\xc6\x92",
	"\xc3\xa1","\xc3\xad","\xc3\xb3","\xc3\xba","\xc3\xb1","\xc3\x91","\xc2\xaa","\xc2\xba","\xc2\xbf","\xe2\x8c\x90","\xc2\xac","\xc2\xbd","\xc2\xbc","\xc2\xa1","\xc2\xab","\xc2\xbb",
	"\xe2\x96\x91","\xe2\x96\x92","\xe2\x96\x93","\xe2\x94\x82","\xe2\x94\xa4","\xe2\x95\xa1","\xe2\x95\xa2","\xe2\x95\x96","\xe2\x95\x95","\xe2\x95\xa3","\xe2\x95\x91","\xe2\x95\x97","\xe2\x95\x9d","\xe2\x95\x9c","\xe2\x95\x9b","\xe2\x94\x90",
	"\xe2\x94\x94","\xe2\x94\xb4","\xe2\x94\xac","\xe2\x94\x9c","\xe2\x94\x80","\xe2\x94\xbc","\xe2\x95\x9e","\xe2\x95\x9f","\xe2\x95\x9a","\xe2\x95\x94","\xe2\x95\xa9","\xe2\x95\xa6","\xe2\x95\xa0","\xe2\x95\x90","\xe2\x95\xac","\xe2\x95\xa7",
	"\xe2\x95\xa8","\xe2\x95\xa4","\xe2\x95\xa5","\xe2\x95\x99","\xe2\x95\x98","\xe2\x95\x92","\xe2\x95\x93","\xe2\x95\xab","\xe2\x95\xaa","\xe2\x94\x98","\xe2\x94\x8c","\xe2\x96\x88","\xe2\x96\x84","\xe2\x96\x8c","\xe2\x96\x90","\xe2\x96\x80",
	"\xce\xb1","\xc3\x9f","\xce\x93","\xcf\x80","\xce\xa3","\xcf\x83","\xc2\xb5","\xcf\x84","\xce\xa6","\xce\x98","\xce\xa9","\xce\xb4","\xe2\x88\x9e","\xcf\x86","\xce\xb5","\xe2\x88\xa9",
	"\xe2\x89\xa1","\xc2\xb1","\xe2\x89\xa5","\xe2\x89\xa4","\xe2\x8c\xa0","\xe2\x8c\xa1","\xc3\xb7","\xe2\x89\x88","\xc2\xb0","\xe2\x88\x99","\xc2\xb7","\xe2\x88\x9a","\xe2\x81\xbf","\xc2\xb2","\xe2\x96\xa0"," ",
};

static void TermOff (void)
{
	if (!termon)
		return;
	termon = 0;
	printf ("\033[0m\033[2J\033[H\033[?25h\033[?1049l");
	fflush (stdout);
#ifdef _WIN32
	SetConsoleMode (conin,oldinmode);
	SetConsoleMode (conout,oldoutmode);
	SetConsoleOutputCP (oldcp);
#else
	tcsetattr (0,TCSANOW,&oldterm);
#endif
}

#ifndef _WIN32
static void TermSignal (int sig)
{
	TermOff ();
	signal (sig,SIG_DFL);
	raise (sig);
}

static void Winch (int sig)
{
	// nothing: the wait for a key ends, and Refresh sees the new size
}
#endif

#ifdef _WIN32
// the console window: its own colors and keys, through the same escape
// sequences as a terminal's (Windows 10 on)
static void TermOn (void)
{
	if (termon)
		return;
	conin = GetStdHandle (STD_INPUT_HANDLE);
	conout = GetStdHandle (STD_OUTPUT_HANDLE);
	if (!GetConsoleMode (conin,&oldinmode) || !GetConsoleMode (conout,&oldoutmode))
	{
		fprintf (stderr,"setup needs a console window\n");
		exit (1);
	}
	oldcp = GetConsoleOutputCP ();
	SetConsoleOutputCP (CP_UTF8);
	SetConsoleMode (conout,oldoutmode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	SetConsoleMode (conin,ENABLE_WINDOW_INPUT);		// keys one by one, no Ctrl+C
	SetConsoleTitleA ("Setup");
	setvbuf (stdout,NULL,_IOFBF,1<<16);
	termon = 1;
	atexit (TermOff);
	printf ("\033[?1049h\033[?25l\033[2J");
	memset (shown,0xff,sizeof(shown));		// all of it, the first time
}
#else
static void TermOn (void)
{
	struct termios t;

	if (termon)
		return;
	if (!isatty (0) || !isatty (1))
	{
		fprintf (stderr,"setup needs a terminal\n");
		exit (1);
	}
	tcgetattr (0,&oldterm);
	t = oldterm;
	t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
	t.c_iflag &= ~(IXON | ICRNL | INLCR);
	t.c_cc[VMIN] = 1;
	t.c_cc[VTIME] = 0;
	tcsetattr (0,TCSANOW,&t);
	termon = 1;
	atexit (TermOff);
	signal (SIGTERM,TermSignal);
	signal (SIGHUP,TermSignal);
	signal (SIGSEGV,TermSignal);
	signal (SIGWINCH,Winch);
	printf ("\033[?1049h\033[?25l\033[2J");
	memset (shown,0xff,sizeof(shown));		// all of it, the first time
}
#endif

/*
 * The 80x25 screen goes in the middle of a bigger terminal; every row is
 * started with a cursor move (a wide terminal doesn't wrap after column
 * 80), and a terminal that changed size is drawn again from scratch
 */
static void Refresh (void)
{
	static const int ansi[8] = {0,4,2,6,1,5,3,7};
	static int	oldcols,oldrows;
	int		i,ch,a,last = -1,at = -1,cols = 80,rows = 25,ox,oy;
#ifdef _WIN32
	CONSOLE_SCREEN_BUFFER_INFO info;

	TermOn ();
	if (GetConsoleScreenBufferInfo (conout,&info))
	{
		cols = info.srWindow.Right - info.srWindow.Left + 1;
		rows = info.srWindow.Bottom - info.srWindow.Top + 1;
	}
#else
	struct winsize ws;

	TermOn ();
	if (!ioctl (1,TIOCGWINSZ,&ws) && ws.ws_col && ws.ws_row)
	{
		cols = ws.ws_col;
		rows = ws.ws_row;
	}
#endif
	if (cols != oldcols || rows != oldrows)
	{
		printf ("\033[0m\033[2J");
		memset (shown,0xff,sizeof(shown));
		oldcols = cols;
		oldrows = rows;
	}
	ox = cols > 80 ? (cols-80)/2 : 0;
	oy = rows > 25 ? (rows-25)/2 : 0;
	for (i=0;i<25*80;i++)
	{
		if (screen[i] == shown[i])
			continue;
		shown[i] = screen[i];
		if (i%80 >= cols || i/80 >= rows)
			continue;				// (a terminal smaller than 80x25)
		if (at != i || i%80 == 0)
			printf ("\033[%d;%dH",oy+i/80+1,ox+i%80+1);
		a = screen[i] >> 8;
		if (a != last)
		{
			printf ("\033[0;%d;%dm",(a & 8 ? 90 : 30)+ansi[a & 7],40+ansi[(a >> 4) & 7]);
			last = a;
		}
		ch = screen[i] & 0xff;
		if (cp437[ch])
			fputs (cp437[ch],stdout);
		else
			putchar (ch);
		at = i+1;
	}
	printf ("\033[0m\033[?25%c",cursoron ? 'h' : 'l');
	fflush (stdout);
}

static void Put (int x, int y, const char *s, int attr)
{
	for ( ; *s && x < 80 ; s++,x++)
		Poke (x,y,(unsigned char)*s,attr);
}

static void Fill (int x, int y, int w, int h, int ch, int attr)
{
	int i,j;

	for (j=0;j<h;j++)
		for (i=0;i<w;i++)
			Poke (x+i,y+j,ch,attr);
}
#else
static void Put (int x, int y, const char *s, int attr)
{
	unsigned long a = TEXTMEM + (y*80+x)*2;

	for ( ; *s && x < 80 ; s++,x++,a+=2)
		_farpokew (_dos_ds,a,(unsigned char)*s | (attr<<8));
}

static void Fill (int x, int y, int w, int h, int ch, int attr)
{
	int i,j;

	for (j=0;j<h;j++)
		for (i=0;i<w;i++)
			_farpokew (_dos_ds,TEXTMEM+((y+j)*80+x+i)*2,ch | (attr<<8));
}
#endif

static void Box (int x, int y, int w, int h, int attr, const char *title)
{
	int i;

	Fill (x,y,w,h,' ',attr);
	for (i=1;i<w-1;i++)
	{
		Fill (x+i,y,1,1,0xcd,attr);
		Fill (x+i,y+h-1,1,1,0xcd,attr);
	}
	for (i=1;i<h-1;i++)
	{
		Fill (x,y+i,1,1,0xba,attr);
		Fill (x+w-1,y+i,1,1,0xba,attr);
	}
	Fill (x,y,1,1,0xc9,attr);
	Fill (x+w-1,y,1,1,0xbb,attr);
	Fill (x,y+h-1,1,1,0xc8,attr);
	Fill (x+w-1,y+h-1,1,1,0xbc,attr);
	if (title)
		Put (x+(w-strlen(title)-2)/2,y," ",attr),
		Put (x+(w-strlen(title))/2,y,title,attr),
		Put (x+(w+strlen(title))/2,y," ",attr);
	// shadow
	for (i=0;i<h;i++)
		if (x+w < 80)
			Fill (x+w,y+1+i < 25 ? y+1+i : 24,1,1,' ',0x08);
	for (i=1;i<=w;i++)
		if (y+h < 25)
			Fill (x+i,y+h,1,1,' ',0x08);
}

static void Cursor (int on)
{
#ifdef HOSTED
	cursoron = on;
#else
	__dpmi_regs r;

	memset (&r,0,sizeof(r));
	r.h.ah = 1;
	r.x.cx = on ? 0x0607 : 0x2000;
	__dpmi_int (0x10,&r);
#endif
}

static void Background (const char *help)
{
	char title[80];

	Fill (0,0,80,25,0xb1,0x19);
	Fill (0,0,80,1,' ',TITLE);
	sprintf (title,"%s Setup",strcmp (dataext,"SOD") && strcmp (dataext,"SDM") ?
		"Wolfenstein 3-D" : "Spear of Destiny");
	Put ((80-strlen(title))/2,0,title,TITLE);
	Put (79-strlen(cfgname)-1,0,cfgname,TITLE);
	Fill (0,24,80,1,' ',TITLE);
	Put (1,24,help,TITLE);
}

/* ------------------------------------------------------------------ */
/* the keyboard (BIOS)                                                 */

#ifdef HOSTED
/*
 * The terminal's keys, as the BIOS would give them: scan code << 8 | ASCII
 * (the grey keys E0h as their ASCII, as INT 16h AH=10h has them)
 */
#ifdef _WIN32
/*
 * The console's keys come with the PC's scan codes, as the BIOS had them;
 * the grey keys (arrows, Home...) with E0h for their ASCII, as INT 16h
 * AH=10h gives them. Shift, Ctrl and Alt by themselves are keys here too
 * (ReadGameKey).
 */
static int ConsoleKey (int wait, int modifiers)	// 0: none within wait ms (-1: forever)
{
	INPUT_RECORD	rec;
	KEY_EVENT_RECORD *k;
	DWORD			got;
	int				scan,ascii;

	for (;;)
	{
		Refresh ();
		if (WaitForSingleObject (conin,wait < 0 ? INFINITE : (DWORD)wait) != WAIT_OBJECT_0)
			return 0;
		if (!ReadConsoleInputA (conin,&rec,1,&got) || !got)
			exit (1);
		if (rec.EventType != KEY_EVENT)
			continue;						// (a resize: Refresh draws it again)
		k = &rec.Event.KeyEvent;
		if (!k->bKeyDown)
			continue;
		scan = k->wVirtualScanCode & 0xff;
		ascii = (unsigned char)k->uChar.AsciiChar;
		switch (k->wVirtualKeyCode)
		{
		case VK_SHIFT: case VK_CONTROL: case VK_MENU: case VK_CAPITAL:
			if (!modifiers)
				continue;
			if (k->wVirtualKeyCode == VK_SHIFT)
				return (k->wVirtualScanCode == 0x36 ? 0x36 : 0x2a) << 8;
			return (k->wVirtualKeyCode == VK_CONTROL ? 0x1d : k->wVirtualKeyCode == VK_MENU ? 0x38 : 0x3a) << 8;
		}
		if (k->dwControlKeyState & ENHANCED_KEY)
		{
			if (scan == 0x1c)
				return 0x1c0d;				// keypad Enter
			if (scan == 0x35)
				return 0x352f;				// keypad /
			return (scan << 8) | 0xe0;
		}
		if ((k->dwControlKeyState & (LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED)) && !(k->dwControlKeyState & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)))
			ascii = 0;						// Alt+key: the scan code alone
		return (scan << 8) | ascii;
	}
}

static int GetKey (void)
{
	return ConsoleKey (-1,0);
}

static int KeyWaiting (void)
{
	INPUT_RECORD	rec[16];
	DWORD			got,i;

	TermOn ();
	if (!PeekConsoleInputA (conin,rec,16,&got))
		return 0;
	for (i=0;i<got;i++)
		if (rec[i].EventType == KEY_EVENT && rec[i].Event.KeyEvent.bKeyDown)
			return 1;
	if (got)
		ReadConsoleInputA (conin,rec,got,&got);	// (nothing but key ups and such)
	return 0;
}
#else
static int ReadByte (int wait)		// -1: nothing within wait ms (-1: forever)
{
	fd_set	fds;
	struct timeval tv;
	unsigned char c;

	FD_ZERO (&fds);
	FD_SET (0,&fds);
	tv.tv_sec = wait/1000;
	tv.tv_usec = (wait%1000)*1000;
	if (select (1,&fds,NULL,NULL,wait < 0 ? NULL : &tv) <= 0)
		return -1;
	if (read (0,&c,1) != 1)
		return -2;
	return c;
}

static int AsciiScan (int c)		// the US keyboard's scan code of a character
{
	static const char lower[] =
		"\0\0" "1234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./";
	static const char upper[] =
		"\0\0" "!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?";
	int i;

	if (c == ' ')
		return 0x39;
	for (i=2;i<0x36 && c;i++)
		if (lower[i] == c || upper[i] == c)
			return i;
	return 0;
}

static int GetKey (void)
{
	int		c,n,p[4],np,fin;

	for (;;)
	{
		Refresh ();
		c = ReadByte (-1);
		if (c == -2)
			exit (1);							// the terminal's gone
		if (c < 0)
			continue;
		if (c == 27)
		{
			c = ReadByte (50);
			if (c < 0)
				return 0x011b;					// Esc by itself
			if (c != '[' && c != 'O')
				return AsciiScan (c) << 8;		// Alt+key
			// CSI / SS3: numbers, then a letter or ~
			np = 0;
			p[0] = p[1] = 0;
			fin = 0;
			for (n=0;n<16;n++)
			{
				fin = ReadByte (50);
				if (fin < 0)
					return 0x011b;
				if (fin >= '0' && fin <= '9')
					p[np] = p[np]*10 + fin-'0';
				else if (fin == ';')
				{
					if (np < 3)
						p[++np] = 0;
				}
				else
					break;
			}
			switch (fin)
			{
			case 'A': return 0x48e0;
			case 'B': return 0x50e0;
			case 'C': return 0x4de0;
			case 'D': return 0x4be0;
			case 'H': return 0x47e0;
			case 'F': return 0x4fe0;
			case 'P': return 0x3b00;
			case 'Q': return 0x3c00;
			case 'R': return 0x3d00;
			case 'S': return 0x3e00;
			case 'M': return 0x1c0d;			// keypad Enter
			case '~':
				switch (p[0])
				{
				case 1: case 7: return 0x47e0;
				case 4: case 8: return 0x4fe0;
				case 2: return 0x52e0;
				case 3: return 0x53e0;
				case 5: return 0x49e0;
				case 6: return 0x51e0;
				case 11: return 0x3b00;
				case 12: return 0x3c00;
				case 13: return 0x3d00;
				case 14: return 0x3e00;
				case 15: return 0x3f00;
				case 17: return 0x4000;
				case 18: return 0x4100;
				case 19: return 0x4200;
				case 20: return 0x4300;
				case 21: return 0x4400;
				case 23: return 0x5700;
				case 24: return 0x5800;
				}
			}
			continue;							// something else: never mind
		}
		if (c == '\r' || c == '\n')
			return 0x1c0d;
		if (c == 127 || c == 8)
			return 0x0e08;
		if (c == '\t')
			return 0x0f09;
		if (c == 3)
			exit (1);							// Ctrl+C
		if (c < 32)
			continue;
		return (AsciiScan (c) << 8) | c;
	}
}

static int KeyWaiting (void)
{
	fd_set	fds;
	struct timeval tv = {0,0};

	FD_ZERO (&fds);
	FD_SET (0,&fds);
	return select (1,&fds,NULL,NULL,&tv) > 0;
}
#endif
#else
static int GetKey (void)			// scan<<8 | ascii
{
	__dpmi_regs r;

	memset (&r,0,sizeof(r));
	r.h.ah = 0x10;
	__dpmi_int (0x16,&r);
	return r.x.ax;
}

static int KeyWaiting (void)
{
	__dpmi_regs r;

	memset (&r,0,sizeof(r));
	r.h.ah = 0x11;
	__dpmi_int (0x16,&r);
	return !(r.x.flags & 0x40);
}
#endif

#define K_UP	0x48
#define K_DOWN	0x50
#define K_LEFT	0x4b
#define K_RIGHT	0x4d
#define K_ENTER	0x1c
#define K_ESC	0x01
#define K_PGUP	0x49
#define K_PGDN	0x51
#define K_HOME	0x47
#define K_END	0x4f
#define K_DEL	0x53

static int Scan (int key)
{
	int scan = key >> 8;

	if (scan == 0xe0 || !scan)
		return 0;
	if (scan == 0x9c)				// keypad Enter (extended read)
		return K_ENTER;
	if (scan == 0x48 || scan == 0x50 || scan == 0x4b || scan == 0x4d)
		return scan;
	return scan;
}

/*
 * ReadGameKey: a key for the game's controls, as the scan code the game's
 * keyboard handler sees.  Shift, Ctrl and Alt make no keystroke for the
 * BIOS, so they're read from its shift flags.
 */
#if defined(HOSTED) && defined(_WIN32)
#define GAMEKEYPROMPT	"Press a key (Esc cancels)"

static int ReadGameKey (void)
{
	int key = ConsoleKey (-1,1);

	if ((key >> 8) == K_ESC)
		return -1;
	return key >> 8;
}
#elif defined(HOSTED)
/*
 * A terminal says nothing when Shift, Ctrl or Alt alone is pressed: those
 * are F1-F4 here (the game's F keys aren't for moving and firing anyway)
 */
#define GAMEKEYPROMPT	"A key, or F1 Ctrl  F2 Alt  F3 L.Shift  F4 R.Shift"

static int ReadGameKey (void)
{
	int key = GetKey ();

	switch (key >> 8)
	{
	case K_ESC: return -1;
	case 0x3b: return 0x1d;
	case 0x3c: return 0x38;
	case 0x3d: return 0x2a;
	case 0x3e: return 0x36;
	case 0: return -1;
	}
	return key >> 8;
}
#else
#define GAMEKEYPROMPT	"Press a key (Esc cancels)"

static int ReadGameKey (void)
{
	int flags,old,key;

	old = _farpeekb (_dos_ds,0x417) & 0x0f;
	for (;;)
	{
		if (KeyWaiting ())
		{
			key = GetKey ();
			if ((key >> 8) == K_ESC)
				return -1;
			if ((key >> 8) == 0x9c)
				return 0x1c;
			if ((key & 0xff) == 0xe0)
				return key >> 8;		// grey keys: the same scan code
			return key >> 8;
		}
		flags = _farpeekb (_dos_ds,0x417) & 0x0f;
		if (flags & ~old & 1) return 0x36;	// right shift
		if (flags & ~old & 2) return 0x2a;	// left shift
		if (flags & ~old & 4) return 0x1d;	// ctrl
		if (flags & ~old & 8) return 0x38;	// alt
		old = flags;
		__dpmi_yield ();
	}
}
#endif

static const char *KeyName (int scan)
{
	static const char *names[0x60] =
	{
		"?","Esc","1","2","3","4","5","6","7","8","9","0","-","=","Backspace","Tab",
		"Q","W","E","R","T","Y","U","I","O","P","[","]","Enter","Ctrl","A","S",
		"D","F","G","H","J","K","L",";","'","`","Left Shift","\\","Z","X","C","V",
		"B","N","M",",",".","/","Right Shift","Keypad *","Alt","Space","Caps Lock","F1","F2","F3","F4","F5",
		"F6","F7","F8","F9","F10","Num Lock","Scroll Lock","Home","Up","Page Up","Keypad -","Left","Keypad 5","Right","Keypad +","End",
		"Down","Page Down","Insert","Delete","?","?","?","F11","F12","?","?","?","?","?","?","?",
	};
	static char buf[8];

	if (scan > 0 && scan < 0x60)
		return names[scan];
	if (scan <= 0)
		return "(none)";
	sprintf (buf,"%02Xh",scan);
	return buf;
}

/* ------------------------------------------------------------------ */
/* forms: a list of fields, Up/Down to pick, Left/Right to change      */

enum {F_CHOICE,F_NUMBER,F_KEY,F_ACTION,F_TEXT,F_STRING,F_SECONDS,F_VOLUME};
#define SECSTEP		5			// F_SECONDS: Left/Right change it by this (0: "Never")

typedef struct
{
	int			type;
	const char	*label;
	int16_t		*value;			// F_CHOICE / F_NUMBER / F_KEY
	int			min,max;		// F_CHOICE: max = number of choices - 1
	const char	**choices;
	int			action;			// F_ACTION: returned by Form
	int			*ivalue;		// instead of value
	char		*str;			// F_STRING (max: max, or MACROLEN)
} field_t;

static int GetValue (field_t *f)
{
	return f->ivalue ? *f->ivalue : *f->value;
}

static void SetValue (field_t *f, int v)
{
	if (f->ivalue)
		*f->ivalue = v;
	else
		*f->value = v;
	dirty = 1;
}

static void ValueText (field_t *f, char *out)
{
	int v;

	switch (f->type)
	{
	case F_CHOICE:
		v = GetValue (f);
		if (v < f->min || v > f->max)
			v = f->min;
		strcpy (out,f->choices[v-f->min]);
		break;
	case F_NUMBER:
		sprintf (out,"%d",GetValue (f));
		break;
	case F_VOLUME:
		// a bar, as in the game's Sound Volume screen: 0-20 in ten blocks
		v = GetValue (f);
		{
			int	i;
			for (i=0;i<10;i++)
				out[i] = v >= (i+1)*2 ? '\xdb' : v == i*2+1 ? '\xdd' : '\xb0';
			sprintf (out+10," %s",v ? (v == MAXVOLUME ? "Full" : "") : "Off");
			if (v && v < MAXVOLUME)
				sprintf (out+11,"%d",v);
		}
		break;
	case F_SECONDS:
		v = GetValue (f);
		if (v)
			sprintf (out,"After %d s",v);
		else
			strcpy (out,"Never");
		break;
	case F_KEY:
		strcpy (out,KeyName (GetValue (f)));
		break;
	case F_STRING:
		sprintf (out,"%.38s",f->str);
		break;
	default:
		out[0] = 0;
	}
}

/*
 * Form: returns the action of the F_ACTION picked with Enter, or -1 for Esc
 */
static int Form (const char *title, field_t *fields, int count, int *cursor,
	const char *note)
{
	int		i,w,h,x,y,key,scan,lw,vw,sel,v;
	char	val[40],line[80];
	field_t	*f;

	lw = vw = 0;
	for (i=0;i<count;i++)
	{
		if ((int)strlen (fields[i].label) > lw)
			lw = strlen (fields[i].label);
		if (fields[i].type == F_CHOICE)
		{
			int j;
			for (j=0;j<=fields[i].max-fields[i].min;j++)
				if ((int)strlen (fields[i].choices[j]) > vw)
					vw = strlen (fields[i].choices[j]);
		}
	}
	if (vw < 14)
		vw = 14;
	for (i=0;i<count;i++)
		if (fields[i].type == F_STRING)
			vw = 40;
	w = lw + vw + 9;
	if (w < (int)strlen (title)+8)
		w = strlen (title)+8;
	if (note && w < (int)strlen (note)+6)
		w = strlen (note)+6;
	h = count + 4 + (note ? 2 : 0);
	x = (80-w)/2;
	y = (25-h)/2;
	sel = *cursor;
	if (sel >= count)
		sel = 0;

	Background ("\x18\x19 choose   \x1b\x1a change   Enter select   Esc back");
	for (;;)
	{
		Box (x,y,w,h,BOX,title);
		for (i=0;i<count;i++)
		{
			f = &fields[i];
			if (f->type == F_TEXT)
			{
				Put (x+3,y+2+i,f->label,DIM);
				continue;
			}
			ValueText (f,val);
			if (f->type == F_ACTION)
				sprintf (line," %-*s ",lw+vw+2,f->label);
			else
				sprintf (line," %-*s  %-*s ",lw,f->label,vw,val);
			Put (x+2,y+2+i,line,i == sel ? HILITE : (f->type == F_ACTION ? YELLOW : BLUE));
		}
		if (note)
			Put (x+3,y+h-2,note,DIM);

		key = GetKey ();
		scan = Scan (key);
		f = &fields[sel];

		switch (scan)
		{
		case K_ESC:
			*cursor = sel;
			return -1;
		case K_UP:
			do sel = (sel+count-1)%count; while (fields[sel].type == F_TEXT);
			break;
		case K_DOWN:
			do sel = (sel+1)%count; while (fields[sel].type == F_TEXT);
			break;
		case K_HOME:
			for (sel=0;fields[sel].type == F_TEXT;sel++);
			break;
		case K_END:
			for (sel=count-1;fields[sel].type == F_TEXT;sel--);
			break;
		case K_LEFT:
		case K_RIGHT:
			if (f->type == F_SECONDS)
			{
				v = GetValue (f)/SECSTEP*SECSTEP + (scan == K_RIGHT ? SECSTEP : -SECSTEP);
				if (scan == K_LEFT && GetValue (f) % SECSTEP)
					v += SECSTEP;			// (an odd one from the CFG: down to the step)
				if (v > f->max) v = f->max;
				if (v < f->min) v = f->min;
				SetValue (f,v);
			}
			else if (f->type == F_VOLUME)
			{
				v = GetValue (f) + (scan == K_RIGHT ? 1 : -1);
				if (v >= f->min && v <= f->max)
					SetValue (f,v);
			}
			else if (f->type == F_CHOICE || f->type == F_NUMBER)
			{
				v = GetValue (f) + (scan == K_RIGHT ? 1 : -1);
				if (v > f->max) v = f->type == F_CHOICE ? f->min : f->max;
				if (v < f->min) v = f->type == F_CHOICE ? f->max : f->min;
				SetValue (f,v);
			}
			break;
		case K_DEL:
			if (f->type == F_KEY)
				SetValue (f,0);
			break;
		case K_ENTER:
			if (f->type == F_ACTION)
			{
				*cursor = sel;
				return f->action;
			}
			if (f->type == F_STRING)
			{
				char	buf[MACROLEN+1];
				int		len,k,c;

				strcpy (buf,f->str);
				len = strlen (buf);
				for (;;)
				{
					sprintf (line," %-*s  %-*.*s ",lw,f->label,vw,vw,
						len > vw-1 ? buf+len-(vw-1) : buf);
					Put (x+2,y+2+sel,line,0x1e);
					k = len > vw-1 ? vw-1 : len;
					Put (x+5+lw+k,y+2+sel,"_",0x1e);
					k = GetKey ();
					c = k & 0xff;
					if ((k >> 8) == K_ESC)
						break;
					if ((k >> 8) == K_ENTER || (k >> 8) == 0x9c)
					{
						strcpy (f->str,buf);
						macrosdirty = dirty = 1;
						break;
					}
					if ((k >> 8) == 0x0e)		// backspace
					{
						if (len)
							buf[--len] = 0;
					}
					else if (c >= ' ' && c < 127 && len < (f->max ? f->max : MACROLEN))
					{
						buf[len++] = c;
						buf[len] = 0;
					}
				}
			}
			else if (f->type == F_KEY)
			{
				int k,j;
				int bw = strlen (GAMEKEYPROMPT)+6;
				Box (40-bw/2,y+h/2-1,bw,3,0x4f,NULL);
				Put (40-bw/2+3,y+h/2,GAMEKEYPROMPT,0x4f);
				k = ReadGameKey ();
				if (k > 0)
				{
					// another control had it: swap
					for (j=0;j<count;j++)
						if (j != sel && fields[j].type == F_KEY && GetValue (&fields[j]) == k)
							SetValue (&fields[j],GetValue (f));
					SetValue (f,k);
				}
				Background ("\x18\x19 choose   \x1b\x1a change   Enter select   Esc back");
			}
			else if (f->type == F_CHOICE || f->type == F_NUMBER)
			{
				v = GetValue (f) + 1;
				if (v > f->max) v = f->min;
				SetValue (f,v);
			}
			else if (f->type == F_SECONDS)
			{
				v = GetValue (f)/SECSTEP*SECSTEP + SECSTEP;
				if (v > f->max) v = f->min;
				SetValue (f,v);
			}
			break;
		}
	}
}

/* ------------------------------------------------------------------ */
/* the screens                                                         */

static const char *sfxnames[] = {"Off","PC Speaker","AdLib / SB / UltraSound"};
static const char *musicnames[] = {"Off","AdLib / SB / UltraSound","General MIDI"};
#ifdef HOSTED
#ifdef _WIN32
static const char *midinames[] = {"OPL3 synth (built in)","FluidSynth","Windows MIDI"};
#else
static const char *midinames[] = {"OPL3 synth (built in)","FluidSynth","System MIDI (ALSA)"};
#endif
#endif
#ifdef HOSTED
static const char *diginames[] = {"Off","Off (PC Speaker)","Off (Sound Source)","On"};
#else
static const char *diginames[] = {"Off","PC Speaker","Sound Source","Sound Blaster / UltraSound"};
#endif
static const char *onoff[] = {"Off","On"};
static const char *leftright[] = {"Turn","Strafe"};
static const char *mbuttons[] = {"(nothing)","Fire","Strafe","Run","Open / Use"};
static const char *joynames[] = {"Off","Port 1","Port 2"};
static const char *skillnames[] =
	{"Can I play, Daddy?","Don't hurt me.","Bring 'em on!","I am Death incarnate!"};

static void SoundScreen (void)
{
	static int cursor;
	char	note[64];
	// General MIDI is AdLib in id's field (so the original game plays
	// that) and midimusic in ours
	int16_t	music = cfg.sm == 1 && cfg.midimusic ? 2 : cfg.sm;
	int16_t	sfxvol = cfg.sfxvolume-1,musvol = cfg.musicvolume-1;
	field_t	f[] =
	{
		{F_CHOICE,"Sound effects",&cfg.sd,0,2,sfxnames},
		{F_CHOICE,"Music",&music,0,2,musicnames},
		{F_CHOICE,"Digitized sound",&cfg.sds,0,3,diginames},
#ifdef HOSTED
		{F_CHOICE,"General MIDI on",&cfg.mididev,0,2,midinames},
#endif
		{F_VOLUME,"Sound effects volume",&sfxvol,0,MAXVOLUME},
		{F_VOLUME,"Music volume",&musvol,0,MAXVOLUME},
	};

#ifdef HOSTED
	strcpy (note,"Through SDL: the AdLib is emulated");
#else
	if (getenv ("ULTRASND"))
		sprintf (note,"ULTRASND=%.30s: the UltraSound is used",getenv ("ULTRASND"));
	else
		sprintf (note,"BLASTER=%.40s",getenv ("BLASTER") ? getenv ("BLASTER") : "(not set)");
#endif
	while (Form ("Sound",f,sizeof(f)/sizeof(f[0]),&cursor,note) != -1)
		;
	cfg.sm = music == 2 ? 1 : music;
	cfg.midimusic = music == 2;
	cfg.sfxvolume = sfxvol+1;
	cfg.musicvolume = musvol+1;
}

static void KeyboardScreen (void)
{
	static int cursor;
	field_t	f[] =
	{
		{F_KEY,"Move forward",&cfg.dirscan[0]},
		{F_KEY,"Move backward",&cfg.dirscan[2]},
		{F_KEY,"Left (turn / strafe)",&cfg.dirscan[3]},
		{F_KEY,"Right (turn / strafe)",&cfg.dirscan[1]},
		{F_CHOICE,"Left and right",&cfg.keystrafe,0,1,leftright},
		{F_KEY,"Fire",&cfg.buttonscan[0]},
		{F_KEY,"Strafe",&cfg.buttonscan[1]},
		{F_KEY,"Run",&cfg.buttonscan[2]},
		{F_KEY,"Open / Use",&cfg.buttonscan[3]},
		{F_KEY,"Knife",&cfg.buttonscan[4]},
		{F_KEY,"Pistol",&cfg.buttonscan[5]},
		{F_KEY,"Machine gun",&cfg.buttonscan[6]},
		{F_KEY,"Chain gun",&cfg.buttonscan[7]},
	};

	while (Form ("Keyboard",f,13,&cursor,
		"Enter, then the key. Del clears. Strafe: the mouse turns.") != -1)
		;
}

static void MouseScreen (void)
{
	static int cursor;
	int		joy,i;
	int16_t	mb[3],jb[4];
	field_t	f[] =
	{
		{F_CHOICE,"Mouse",&cfg.mouseenabled,0,1,onoff},
		{F_NUMBER,"Mouse sensitivity",&cfg.mouseadjustment,0,20},
		{F_CHOICE,"Left button",&mb[0],0,4,mbuttons},
		{F_CHOICE,"Right button",&mb[1],0,4,mbuttons},
		{F_CHOICE,"Middle button",&mb[2],0,4,mbuttons},
		{F_TEXT,""},
		{F_CHOICE,"Joystick",0,0,2,joynames,0,&joy},
		{F_CHOICE,"Gravis GamePad",&cfg.joypadenabled,0,1,onoff},
		{F_CHOICE,"Progressive joystick",&cfg.joystickprogressive,0,1,onoff},
		{F_CHOICE,"Joystick button 1",&jb[0],0,4,mbuttons},
		{F_CHOICE,"Joystick button 2",&jb[1],0,4,mbuttons},
		{F_CHOICE,"Joystick button 3",&jb[2],0,4,mbuttons},
		{F_CHOICE,"Joystick button 4",&jb[3],0,4,mbuttons},
	};

	// the game's button values are bt_nobutton (-1), attack, strafe, run, use
	for (i=0;i<3;i++)
		mb[i] = cfg.buttonmouse[i]+1;
	for (i=0;i<4;i++)
		jb[i] = cfg.buttonjoy[i]+1;
	joy = cfg.joystickenabled ? cfg.joystickport+1 : 0;

#ifdef HOSTED
	while (Form ("Mouse and joystick",f,13,&cursor,"No joysticks here yet.") != -1)
#else
	while (Form ("Mouse and joystick",f,13,&cursor,NULL) != -1)
#endif
		;

	for (i=0;i<3;i++)
		cfg.buttonmouse[i] = mb[i]-1;
	for (i=0;i<4;i++)
		cfg.buttonjoy[i] = jb[i]-1;
	cfg.joystickenabled = joy != 0;
	if (joy)
		cfg.joystickport = joy-1;
}

static void MacroScreen (void)
{
	static int cursor;
	static const char *labels[10] =
		{"Alt+1","Alt+2","Alt+3","Alt+4","Alt+5","Alt+6","Alt+7","Alt+8","Alt+9","Alt+0"};
	field_t	f[10];
	int		i;

	memset (f,0,sizeof(f));
	for (i=0;i<10;i++)
	{
		f[i].type = F_STRING;
		f[i].label = labels[i];
		f[i].str = macros[i];
	}
	while (Form ("Chat macros",f,10,&cursor,"In co-op: T, then Alt+number. Enter edits.") != -1)
		;
}

static void DisplayScreen (void)
{
	static int cursor;
	field_t	f[] =
	{
		{F_NUMBER,"View size (4-20)",&cfg.viewsize,4,20},
#ifdef HOSTED
		{F_CHOICE,"Widescreen (16:9)",&widescreen,0,1,onoff},
#else
		{F_CHOICE,"Widescreen (16:9 VESA)",&widescreen,0,1,onoff},
#endif
	};

	while (Form ("Display",f,2,&cursor,"20 fills the screen: no border") != -1)
		;
}

static void RunGame (const char *const *args)
{
	const char *argv[40];
	int		n = 0,i;

#ifdef HOSTED
#ifdef _WIN32
	if (access (gamepath,0))
#else
	if (access (gamepath,X_OK))
#endif
	{
		Background ("");
		Box (12,10,56,6,0x4f,"Error");
		Put (15,12,gameexe,0x4f);
		Put (15+strlen (gameexe),12," isn't here or next to setup:",0x4f);
#ifdef _WIN32
		Put (15,13,"reinstall the game, or copy it here",0x4f);
#else
		Put (15,13,"build it (cd linux; make), or copy it here",0x4f);
#endif
		GetKey ();
		return;
	}
#else
	if (!Exists (gameexe))
	{
		Background ("");
		Box (16,10,48,5,0x4f,"Error");
		Put (19,12,gameexe,0x4f);
		Put (19+strlen (gameexe),12," isn't in this directory",0x4f);
		GetKey ();
		return;
	}
#endif

	argv[n++] = gameexe;
	for (i=0;args && args[i] && n < 39;i++)
		argv[n++] = args[i];
	argv[n] = NULL;

	{
		// what it runs, for WOLFLOG.TXT (the game adds to it)
		FILE	*log = fopen ("WOLFLOG.TXT","a");
		time_t	t = time (NULL);

		if (log)
		{
			fprintf (log,"\n==== %ssetup runs:",ctime (&t));
			for (i=0;argv[i];i++)
				fprintf (log," %s",argv[i]);
			fprintf (log,"%s\n",args ? "" : "   (the main menu's \"run the game\": single player)");
			fclose (log);
		}
	}

#ifdef HOSTED
	TermOff ();
#ifdef _WIN32
	{
		// spawn quotes nothing: an argument with a space in it (a name)
		// goes in quotes
		static char	quoted[40][300];
		intptr_t	r;

		for (i=0;argv[i];i++)
			if (strchr (argv[i],' ') || !argv[i][0])
			{
				snprintf (quoted[i],sizeof(quoted[i]),"\"%s\"",argv[i]);
				argv[i] = quoted[i];
			}
		r = _spawnv (_P_WAIT,gamepath,(const char *const *)argv);
		if (r != -1)
			exit ((int)r);
	}
#else
	execv (gamepath,(char *const *)argv);
#endif
	printf ("Couldn't run %s: %s\n",gamepath,strerror (errno));
#else
	Fill (0,0,80,25,' ',0x07);
	Cursor (1);
	{
		__dpmi_regs r;
		memset (&r,0,sizeof(r));
		r.h.ah = 2;					// cursor home
		__dpmi_int (0x10,&r);
	}
	execv (gameexe,(char *const *)argv);
	printf ("Couldn't run %s\n",gameexe);
#endif
	exit (1);
}

static const char *gamenames[] = {"Co-op","Deathmatch"};
#ifdef HOSTED
static const char *netnames[] =
	{"UDP (Linux / Windows)","IPX: join DOSBox's IPXNET","IPX: be the IPXNET server",
	 "TCP: connect to a server","TCP: be the server"};
#endif

static void NetworkScreen (int standalone)
{
	static int cursor;
	char	nodes[4],ep[4],lv[4],sk[4],tl[8],fl[8],bt[8],bs[4],fd[8],ir[8];
	const char *args[32];
	int		n,act;
	field_t	f[] =
	{
		{F_CHOICE,"Game",0,0,1,gamenames,0,&net_dm},
		{F_STRING,"Your name",0,0,NAMELEN,0,0,0,net_name},
		{F_NUMBER,"Players (co-op)",0,2,4,0,0,&net_nodes},
		{F_NUMBER,"Episode",0,1,6,0,0,&net_episode},
		{F_NUMBER,"Level",0,1,21,0,0,&net_level},
		{F_CHOICE,"Skill",0,0,3,skillnames,0,&net_skill},
		{F_CHOICE,"Friendly fire (co-op)",0,0,1,onoff,0,&net_ff},
		{F_SECONDS,"Food comes back (co-op)",0,0,255,0,0,&net_food},
		{F_CHOICE,"Enemies (deathmatch)",0,0,1,onoff,0,&net_monsters},
		{F_CHOICE,"Time a level (deathmatch)",0,0,NUMTIMES-1,timenames,0,&net_time},
		{F_CHOICE,"Frags to win (deathmatch)",0,0,NUMFRAGS-1,fragnames,0,&net_frags},
		{F_SECONDS,"Items come back (deathmatch)",0,0,300,0,0,&net_itemsecs},
		{F_NUMBER,"Bots (deathmatch)",0,0,14,0,0,&net_bots},
		{F_CHOICE,"Bot skill",0,0,3,botskillnames,0,&net_botskill},
#ifdef HOSTED
		{F_CHOICE,"Network",0,0,4,netnames,0,&net_ipx},
		{F_STRING,"Connect to",0,0,40,0,0,0,net_connect},
#endif
		{F_ACTION,"Start the network game",0,0,0,0,1},	// (no room for a blank line)
	};

	f[3].max = episodes;
	f[4].max = levels;

	for (;;)
	{
#ifdef HOSTED
		act = Form ("Network game",f,17,&cursor,
#else
		act = Form ("Network game (IPX)",f,15,&cursor,
#endif
			"Co-op: player 1's settings count. Deathmatch: the game's.");
		if (act == -1)
		{
			SaveNet ();
			return;
		}

		SaveNet ();
		if (dirty && !standalone)
			SaveConfig ();
		n = 0;
		sprintf (nodes,"%d",net_nodes);
		sprintf (ep,"%d",net_episode);
		sprintf (lv,"%d",net_level);
		sprintf (sk,"%d",net_skill);
		sprintf (tl,"%d",net_timelimit);
		sprintf (fl,"%d",net_fraglimit);
		if (net_dm)
		{
			args[n++] = "-deathmatch";
			if (net_monsters)
				args[n++] = "-monsters";
			args[n++] = "-timelimit"; args[n++] = tl;
			args[n++] = "-fraglimit"; args[n++] = fl;
			sprintf (ir,"%d",net_itemsecs);
			args[n++] = "-itemrespawn"; args[n++] = ir;
			if (net_bots)
			{
				sprintf (bt,"%d",net_bots);
				sprintf (bs,"%d",net_botskill);
				args[n++] = "-bots"; args[n++] = bt;
				args[n++] = "-botskill"; args[n++] = bs;
			}
		}
		else
		{
			args[n++] = "-nodes"; args[n++] = nodes;
		}
		if (episodes > 1)
		{
			args[n++] = "-episode"; args[n++] = ep;
		}
		args[n++] = "-level"; args[n++] = lv;
		args[n++] = "-skill"; args[n++] = sk;
		if (!net_ff && !net_dm)
			args[n++] = "-nofriendlyfire";
		if (net_food && !net_dm)
		{
			sprintf (fd,"%d",net_food);
			args[n++] = "-foodrespawn"; args[n++] = fd;
		}
#ifdef HOSTED
		if (net_ipx == 4)
			args[n++] = "-tcpserver";
		else if (net_ipx == 3)
		{
			args[n++] = "-tcp";
			args[n++] = net_connect[0] ? net_connect : "localhost";
		}
		else if (net_ipx == 2)
			args[n++] = "-ipxserver";
		else if (net_ipx == 1)
		{
			args[n++] = "-ipxnet";
			args[n++] = net_connect[0] ? net_connect : "localhost";
		}
		else if (net_connect[0])
		{
			args[n++] = "-connect"; args[n++] = net_connect;
		}
#endif
		args[n] = NULL;
		RunGame (args);
	}
}

/*
 * SinglePlayerScreen: the episode, level and skill to start at (the game
 * goes straight there), and the debug keys
 */
static void SinglePlayerScreen (void)
{
	static int cursor;
	char	ep[4],lv[4],sk[4];
	const char *args[12];
	int		n,act;
	field_t	f[] =
	{
		{F_NUMBER,"Episode",0,1,6,0,0,&sp_episode},
		{F_NUMBER,"Level",0,1,21,0,0,&sp_level},
		{F_CHOICE,"Skill",0,0,3,skillnames,0,&sp_skill},
		{F_CHOICE,"Debug keys (cheats)",0,0,1,onoff,0,&sp_debug},
		{F_TEXT,""},
		{F_ACTION,"Start the game at this level",0,0,0,0,1},
		{F_ACTION,"Run the game (title screen, menus)",0,0,0,0,2},
	};

	f[0].max = episodes;
	f[1].max = levels;

	for (;;)
	{
		// the first field: no Episode when there's one
		act = Form ("Single player",episodes > 1 ? f : f+1,episodes > 1 ? 7 : 6,&cursor,
			sp_debug ? "Then in the game: Left Shift+Alt+Backspace, Tab+key"
			         : "MLI works anyway, and Tab+G+F10 (god mode)");
		SaveSingle ();
		if (act == -1)
			return;

		SaveConfig ();
		n = 0;
		if (act == 1)
		{
			sprintf (ep,"%d",sp_episode);
			sprintf (lv,"%d",sp_level);
			sprintf (sk,"%d",sp_skill);
			if (episodes > 1)
			{
				args[n++] = "-episode"; args[n++] = ep;
			}
			args[n++] = "-level"; args[n++] = lv;
			args[n++] = "-skill"; args[n++] = sk;
		}
		if (sp_debug)
			args[n++] = DebugParm ();
		args[n] = NULL;
		RunGame (args);
	}
}

static int Confirm (const char *question)
{
	int key;

	Box (20,10,40,5,0x4f,NULL);
	Put (40-strlen (question)/2,11,question,0x4f);
	Put (31,13,"Y = yes, N = no",0x4f);
	for (;;)
	{
		key = toupper (GetKey () & 0xff);
		if (key == 'Y')
			return 1;
		if (key == 'N' || key == 27)
			return 0;
	}
}

static void Restore (void)
{
#ifdef HOSTED
	TermOff ();
#else
	Fill (0,0,80,25,' ',0x07);
	Cursor (1);
#endif
}

static void MainScreen (void)
{
	static int cursor;
	int		act;
	field_t	f[] =
	{
		{F_ACTION,"Sound",0,0,0,0,1},
		{F_ACTION,"Keyboard",0,0,0,0,2},
		{F_ACTION,"Mouse and joystick",0,0,0,0,3},
		{F_ACTION,"Display",0,0,0,0,4},
		{F_ACTION,"Single player game (level, cheats)",0,0,0,0,10},
		{F_ACTION,"Chat macros",0,0,0,0,9},
#ifdef HOSTED
		{F_ACTION,"Network game (co-op, deathmatch)",0,0,0,0,5},
#else
		{F_ACTION,"Network game (IPX co-op, deathmatch)",0,0,0,0,5},
#endif
		{F_TEXT,""},
		{F_ACTION,"Save settings and run the game",0,0,0,0,6},
		{F_ACTION,"Save settings and exit",0,0,0,0,7},
		{F_ACTION,"Exit without saving",0,0,0,0,8},
	};

	for (;;)
	{
		act = Form ("Main menu",f,11,&cursor,haveconfig ? NULL : "No CONFIG yet: these are the defaults.");
		switch (act)
		{
		case 1: SoundScreen (); break;
		case 2: KeyboardScreen (); break;
		case 3: MouseScreen (); break;
		case 4: DisplayScreen (); break;
		case 9: MacroScreen (); break;
		case 10: SinglePlayerScreen (); break;
		case 5: NetworkScreen (0); break;
		case 6:
			SaveConfig ();
			if (sp_debug)
			{
				const char *args[2];
				args[0] = DebugParm ();
				args[1] = NULL;
				RunGame (args);
			}
			else
				RunGame (NULL);
			break;
		case 7:
			SaveConfig ();
			Restore ();
			printf ("Settings saved to %s\n",cfgname);
			return;
		case -1:
			if (dirty && Confirm ("Save the changes?"))
				SaveConfig ();
			Restore ();
			return;
		case 8:
			Restore ();
			return;
		}
	}
}

int main (int argc, char **argv)
{
	const char *base;
	int		ipx,i;

	base = strrchr (argv[0],'/');
	if (!base) base = strrchr (argv[0],'\\');
	base = base ? base+1 : argv[0];
	ipx = !strnicmp (base,"ipxsetup",8);

#ifdef HOSTED
	// -data DIR: the game's files (and its settings) are there; the game
	// runs there too
	for (i=1;i<argc-1;i++)
		if (!strcmp (argv[i],"-data"))
		{
			if (chdir (argv[i+1]))
			{
				printf ("Can't go to %s\n",argv[i+1]);
				return 1;
			}
			memmove (argv+i,argv+i+2,(argc-i-1)*sizeof(*argv));
			argc -= 2;
			break;
		}
#endif

	FindGame ();
	LoadConfig ();
	LoadNet ();
	LoadSingle ();
	LoadMacros ();
	LoadVideo ();

	for (i=1;i<argc;i++)
		if (!strcmp (argv[i],"/?") || !strcmp (argv[i],"-?") || !stricmp (argv[i],"-h")
		|| !stricmp (argv[i],"--help"))
		{
			printf ("%s: setup for %s (edits %s)\n\n",ipx ? "IPXSETUP" : "SETUP",gameexe,cfgname);
			printf ("  setup               the setup menus\n");
			printf ("  ipxsetup            the network game menu\n");
			printf ("  ipxsetup [options]  runs %s -nodes 2 [options] straight away\n",gameexe);
			printf ("                      (-nodes N, -episode N, -level N, -skill 0-3,\n");
			printf ("                       -nofriendlyfire, and any other game option)\n");
			printf ("  ipxsetup -deathmatch [options]  joins (or starts) a deathmatch\n");
#ifdef HOSTED
			printf ("  -data DIR           the game's files are in DIR (else the current one)\n");
#endif
			return 0;
		}

	if (ipx && argc > 1)
	{
		// IPXSETUP.EXE style: the options go to the game
		const char *args[64];
		int n = 0,hasnodes = 0;

		for (i=1;i<argc && n < 60;i++)
		{
			if (!stricmp (argv[i],"-nodes") || !stricmp (argv[i],"-deathmatch")
			|| !stricmp (argv[i],"-dm"))
				hasnodes = 1;
			args[n++] = argv[i];
		}
		if (!hasnodes)
		{
			args[n++] = "-nodes";
			args[n++] = "2";
		}
		args[n] = NULL;
		RunGame (args);
		return 1;
	}

	Cursor (0);
	if (ipx)
	{
		NetworkScreen (1);
		Restore ();
	}
	else
		MainScreen ();
	return 0;
}
