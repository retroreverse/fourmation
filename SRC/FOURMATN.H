/*
 *   FOURMATN.H
 *
 *   FOURmation for The Major BBS: records, game states and routines of DPIFOUR.DLL.
 */

#define NAMSIZ      30              /* User-IDs and names of winners         */
#define RNKSIZ      16              /* name of a rank                        */
#define BRDROWS     10              /* rows 1-8, with an edge on both sides  */
#define BRDCOLS     8               /* columns 1-7, with an edge on the left */
#define NROWS       8
#define NCOLS       7

#define VERSION     "v.210"
#define PROMPT      ':'             /* prompt character inside the module    */
#define CHLGTIM     120             /* seconds that a challenge stands       */
#define TICKTIM     30              /* seconds between two idle_tick()s      */
#define DEMOEND     0x1c21          /* DOS date: 01/01/94                    */

/* usrptr->substt */

#define ST_ENTER    0               /* coming in                             */
#define ST_MENU     1               /* main menu                             */
#define ST_AGAIN    2               /* asked again whom to challenge         */
#define ST_SELECT   3               /* asked whom to challenge               */
#define ST_WATCH    4               /* asked which game to watch             */
#define ST_ANSWER   5               /* asked to answer a challenge           */
#define ST_PICK     6               /* asked for a User-ID                   */
#define ST_INFO     7               /* information center                    */
#define ST_INFO2    8
#define ST_PLAY     10              /* playing or watching                   */

/* player.mode */

#define MD_NONE     0
#define MD_MENU     1
#define MD_WATCH    2
#define MD_PLAY     3

/* What stands in game.board[][] */

#define TL_EMPTY    0
#define TL_CHAL     1               /* the challenger's X                    */
#define TL_OPPO     2               /* the opponent's O                      */
#define TL_CHALWON  10              /* the same, part of a row of four       */
#define TL_OPPOWON  20
#define TL_EDGE     999
#define WONMULT     10

/* game.dir */

#define DR_DOWN     1
#define DR_FALLING  2               /* from upper left to lower right        */
#define DR_ACROSS   3
#define DR_RISING   4
#define NDIRS       5

/* stats.rank */

#define RK_SLACKER  0
#define RK_NOVICE   1
#define RK_AMATEUR  2
#define RK_APPRENT  3
#define RK_EXPERT   4
#define RK_MASTER   5

#ifdef GCWINNT
typedef short BTVINT;
#define USR(n)           (usroff(n))
#define USRCLS(n)        (usroff(n)->usrcls)
#pragma pack(push, 1)
#else
typedef int BTVINT;
#define USR(n)           (&user[n])
#define USRCLS(n)        (user[n].class)
#endif

struct stats {                      /* DPIFOUR.DAT                           */
     char userid[NAMSIZ]; /* +0x00 User ID used as the record key. */
     BTVINT points; /* +0x1E Points earned in completed games. */
     BTVINT rank; /* +0x20 Numeric rank used for the display name. */
     BTVINT wins; /* +0x22 Wins credited to the user. */
     BTVINT losses; /* +0x24 Losses charged to the user. */
     BTVINT ties; /* +0x26 Games that ended in a draw. */
     BTVINT spare; /* +0x28 Reserved record word. */
};

#ifdef GCWINNT
#pragma pack(pop)
#endif

struct player {                     /* what each channel is doing            */
     char name[NAMSIZ];             /* who challenged this user              */
     char spare1[NAMSIZ]; /* Reserved name buffer. */
     char rank[RNKSIZ];             /* name of the rank                      */
     char spare2[80]; /* Reserved session storage. */
     int ranked;                    /* 1=set_rank() has been here            */
     int timer;                     /* seconds left for a challenge          */
     int chall;                     /* who challenged, or was challenged     */
     int oldstt;                    /* substate to return to                 */
     int opp;                       /* opponent                              */
     int game;                      /* number of the game, from 0            */
     int mode; /* Current module activity, one of the MD_* values. */
     int idle;                      /* ticks since the last move             */
#ifdef GCWINNT
     int invite[64];                /* bit per channel: challenge stands     */
#else
     int invite[16];                /* bit per channel: challenge stands     */
#endif
};

struct game {
     char winner[NAMSIZ];           /* who made the last move                */
     int board[BRDROWS][BRDCOLS]; /* Tile grid with sentinel cells around the playable area. */
     int chal;                      /* channel of the challenger, -1=free    */
     int oppo;                      /* channel of the opponent               */
     int turn;                      /* channel that is to move               */
     int points;                    /* what the winner gets                  */
     int dir;                       /* direction of the row of four          */
     int row;                       /* last move                             */
     int col; /* Column of the last move. */
};

#ifdef GCWINNT
void EXPORT init__dpifour(void);
#else
void init__dpifour(void);
#endif
int logon(void);
void hangup(void);
void shutdown_game(void);
int game_input(void);
int main_menu(void);
void new_player(int usn);
int info_menu(void);
void play_menu(void);
void list_available(void);
void challenge(void);
void challenge_watcher(void);
void pick_player(void);
void start_game(int chal, int oppo, int num);
void set_points(int chal, int oppo, int num);
void ansi_board(int num, int usn);
void text_board(int num, int usn);
int free_game(void);
int new_game(int chal, int oppo);
void show_info(void);
void list_games(void);
void watch_game(void);
void show_games(void);
void play_input(void);
void check_player(int usn);
void scan_players(void);
void show_board(void);
void say(void);
void show_help(char *topic);
void drop_tile(int col);
void place_tile(int row, int col, int tile, int num);
void tie_game(void);
void tell_all(void);
void tell_game(void);
void show_watchers(void);
void tell_watchers(void);
void win_game(void);
void forfeit(int usn);
void name_rank(int usn);
void set_rank(int usn);
void clear_watchers(void);
void answer_challenge(void);
void show_ranking(void);
void idle_tick(void);
int random_to(int limit);
void mark_row(void);
void show_stats(void);
void whose_turn(void);
void whisper(void);
void send_whisper(void);
int our_state(void);
int find_names(void);
void whisper_to(int usn, int first);
void set_invite(int usn, int chan, int on);
void mark_invite(struct player *plr, int chan, int on);
int valid_code(char *text);
