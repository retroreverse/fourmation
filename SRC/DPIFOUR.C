/*
 *   DPIFOUR.C
 *
 *   FOURmation 2.1 for The Major BBS 6.
 *   Two players drop tiles into a frame of seven columns; the first to get
 *   four in a row wins.  Others can watch, talk and whisper.
 *
 *   Players, games and statistics are arrays; a user is known by the number
 *   of the channel, a game by its index.
 */

#include "gcomm.h"
#include "majorbbs.h"
#ifdef GCWINNT
#include <stdlib.h>
#endif
#include "dpifour.h"
#include "fourmatn.h"

FILE *spare_file;                   /* not used                              */
int show_sent;                      /* MSFOUR: confirm messages              */
int spare_option;                   /* not used                              */
int show_whispers;                  /* WSFOUR: confirm whispers              */
int our_number;                     /* our module number                     */
int active;                         /* 0=no activation code: no games        */
int max_games; /* Number of game slots configured at startup. */
struct stats *stats;                /* statistics of each channel            */
struct stats *mystat;               /* those of the current user             */
struct stats tmp_stat; /* Scratch record used when acquiring saved statistics. */
struct player *players; /* Session state indexed by terminal channel. */
struct player *me;                  /* the current user                      */
struct game *games; /* Slots for active games and their boards. */
struct game *spare_game;            /* not used                              */
int next_answer;                    /* which answer to give to a lone talker */
#ifdef GCWINNT
HMCVFILE catalog;                   /* DPIFOUR.MCV                           */
#else
FILE *catalog;                      /* DPIFOUR.MCV                           */
#endif
BTVFILE *stat_file;                 /* DPIFOUR.DAT                           */

struct module dpifour={             /* module interface block                */
     "",                            /*    description, from DPIFOUR.MDF      */
     logon,                         /*    user logon supplemental routine    */
     game_input,                    /*    input routine if selected          */
     dfsthn,                        /*    status-input routine if selected   */
     NULL,                          /*    "injoth" routine for this module   */
     NULL,                          /*    user logoff supplemental routine   */
     hangup,                        /*    hangup (lost carrier) routine      */
     NULL,                          /*    midnight cleanup routine           */
     NULL,                          /*    delete-account routine             */
     shutdown_game                  /*    finish-up (sys shutdown) routine   */
};

/* Register the module, load configuration, and allocate game and channel state. */
#ifdef GCWINNT
void EXPORT init__dpifour(void)
#else
void init__dpifour()
#endif
{
    char *code;
    char date[10];
    int i;
    int now; /* Current date in DOS format. */
    int expires; /* Demo expiration date in DOS format. */

    catalog = opnmsg("dpifour.mcv");
    setmbk(catalog);
    stzcpy(dpifour.descrp, gmdnam("DPIFOUR.MDF"), MNMSIZ);
    our_number = register_module(&dpifour);
    max_games = numopt(MAXGAMES, 1, 20);
    show_sent = ynopt(MSFOUR);
    show_whispers = ynopt(WSFOUR);
    stats = (struct stats *)alcmem(nterms * sizeof(struct stats));
    setmem(stats, nterms * sizeof(struct stats), 0);
    players = (struct player *)alcmem(nterms * sizeof(struct player));
    setmem(players, nterms * sizeof(struct player), 0);
    games = (struct game *)alcmem(max_games * sizeof(struct game));
    setmem(games, max_games * sizeof(struct game), 0);
    stat_file = opnbtv("dpifour.dat", sizeof(struct stats));
    setbtv(stat_file);
    for (i = 0; i < max_games; i++) {
        games[i].chal = -1;
        games[i].oppo = -1;
    }
    rtkick(TICKTIM, idle_tick);
    code = stgopt(CODE);
    now = today();
    expires = DEMOEND;
    if (now >= expires && !valid_code(code)) {
        shocst("DPIFOUR: FOURmation", "Activation Code Missing - Module Disabled");
        active = 0;
    }
    if (now < expires && !valid_code(code)) {
        sprintf(date, "%s", ncdate(DEMOEND));
        shocst("DPIFOUR: FOURmation Demo Version", "Demo Version Expires: %s", date);
        active = 1;
    }
    if (valid_code(code)) {
        active = 1;
    }
}

/* Clear outstanding invitations involving the channel that has just logged on. */
int logon()
{
    int i;

    for (i = 0; i < nterms; i++) {
        set_invite(i, usrnum, 0);
        set_invite(usrnum, i, 0);
        players[i].timer = 0;
    }
    return(0);
}

/* Announce a disconnect and award the game if an active player dropped carrier. */
void hangup()
{
    mystat = &stats[usrnum];
    me = &players[usrnum];
    setmbk(catalog);
    btumil(usrnum, 127);
    if (our_state() == usrptr->state && usrptr->substt == ST_PLAY) {
        prfmsg(FOURSLAM, mystat);
        tell_game();
        if (me->mode == MD_PLAY) {
            prfmsg(SLAMVCTR, &stats[me->opp], mystat);
            clear_watchers();
            stats[me->opp].wins++;
            stats[me->opp].points += games[me->game].points;
            mystat->losses++;
            setbtv(stat_file);
            if (acqbtv(&tmp_stat, mystat, 0)) {
                updbtv(&stats[usrnum]);
            }
            if (acqbtv(&tmp_stat, &stats[me->opp], 0)) {
                updbtv(&stats[me->opp]);
            }
            prfmsg(BEATCHKN, &stats[me->opp], mystat);
            if (uacoff(me->opp)->ansifl & ANSON) {
                ansi_board(me->game, me->opp);
            } else {
                text_board(me->game, me->opp);
            }
            prfmsg(FOURSHRT);
            USR(me->opp)->substt = ST_MENU;
            outprf(me->opp);
            clrprf();
            prf("");
            USR(me->opp)->substt = ST_MENU;
            players[me->opp].mode = MD_MENU;
            me->mode = MD_NONE;
            players[me->opp].timer = 0;
            me->timer = 0;
            mark_invite(me, me->opp, 0);
            set_invite(me->opp, usrnum, 0);
            players[me->opp].chall = -1;
            me->chall = -1;
            setmem(&games[me->game], NAMSIZ, 0);
            strcpy(games[me->game].winner, "none");
            games[me->game].chal = -1;
            games[me->game].oppo = -1;
            games[me->game].turn = -1;
            games[me->game].points = 0;
            players[me->opp].game = -1;
            me->game = -1;
            players[me->opp].opp = -1;
            me->opp = -1;
        }
    }
}

/* Close the module's message catalog and statistics file. */
void shutdown_game()
{
    clsmsg(catalog);
    clsbtv(stat_file);
}

/* Dispatch terminal input according to the player's current substate. */
int game_input()
{
    int i;
    int found; /* Whether an outstanding challenge was found on entry. */

    mystat = &stats[usrnum];
    me = &players[usrnum];
    setmbk(catalog);
    setbtv(stat_file);
    found = 0;
    usrptr->flags |= X2MAIN;
    switch (usrptr->substt) {
    case ST_ENTER:
        if (!hasmkey(KEYFOUR)) {
            prfmsg(HITROAD);
            btupmt(usrnum, 0);
            return(0);
        }
        if (acqbtv(&stats[usrnum], usaptr, 0)) {
            if (mystat->points == 0 && mystat->wins == 0 && mystat->losses == 0 && mystat->ties == 0) {
                prfmsg(INFO);
                prfmsg(GOODLUCK, mystat);
            } else {
                prfmsg(WELBACK, mystat);
            }
        } else {
            new_player(usrnum);
            prfmsg(INFO);
            prfmsg(GOODLUCK, mystat);
        }
        /* Original: && for &, here and wherever a bit of invite[] is tested; any
           challenge within the same 16 channels will do. */
        for (i = 0; i < nterms; i++) {
            if (players[i].invite[usrnum / 16] && (1 << (usrnum % 16))) {
                me->chall = i;
                found++;
                break;
            }
        }
        if (found == 0) {
            prfmsg(FOURMM1, VERSION);
            usrptr->substt = ST_MENU;
            me->mode = MD_MENU;
            usrptr->flags &= ~INJOIP;
            btupmt(usrnum, PROMPT);
        } else {
            prfmsg(REQUIZ, &stats[i]);
            outprf(usrnum);
            clrprf();
            prf("");
            usrptr->substt = ST_ANSWER;
            usrptr->flags &= ~INJOIP;
            btupmt(usrnum, PROMPT);
        }
        break;
    case ST_MENU:
        if (!main_menu()) {
            return(0);
        }
        break;
    case ST_AGAIN:
    case ST_SELECT:
        challenge();
        break;
    case ST_WATCH:
        watch_game();
        break;
    case ST_ANSWER:
        answer_challenge();
        break;
    case ST_PICK:
        pick_player();
        break;
    case ST_INFO:
    case ST_INFO2:
        if (!info_menu()) {
            return(0);
        }
        break;
    case ST_PLAY:
        play_input();
        break;
    }
    outprf(usrnum);
    prf("");
    return(1);
}

/* Dispatch a choice from the main game menu. */
int main_menu()
{
    setmbk(catalog);
    setbtv(stat_file);
    if (margc == 0) {
        usrptr->substt = ST_MENU;
        prfmsg(FOURSHRT);
    } else if (sameas(margv[0], "exit") || sameas(margv[0], "x")) {
        prfmsg(ADIOS);
        btupmt(usrnum, 0);
        return(0);
    } else if (sameas(margv[0], "help")) {
        if (margc == 1) {
            usrptr->substt = ST_MENU;
            prfmsg(HLPMAIN);
            prfmsg(FOURSHRT);
        } else {
            usrptr->substt = ST_MENU;
            show_help(margv[1]);
            prfmsg(FOURSHRT);
        }
    } else if (sameas(margv[0], "1")) {
        if (active == 0) {
            prfmsg(DEMODONE, VERSION);
            prfmsg(ADIOS);
            btupmt(usrnum, 0);
            return(0);
        }
        play_menu();
    } else if (sameas(margv[0], "2")) {
        list_games();
    } else if (sameas(margv[0], "3") || sameas(margv[0], "help")) {
        usrptr->substt = ST_INFO2;
        prfmsg(CNTRMENU);
    } else if (sameas(margv[0], "?")) {
        usrptr->substt = ST_MENU;
        prfmsg(FOURMM1, VERSION);
    } else {
        usrptr->substt = ST_MENU;
        prfmsg(FOURSHRT);
    }
    return(1);
}

/* Create the statistics record for a user entering FOURmation for the first time. */
void new_player(int usn)
{
    struct stats *p;

    p = &stats[usn];
    setmem(p, NAMSIZ, 0);
    strncpy(p->userid, uacoff(usn)->userid, NAMSIZ);
    p->points = 0;
    p->rank = RK_NOVICE;
    p->wins = 0;
    p->losses = 0;
    p->ties = 0;
    p->spare = 0;
    setbtv(stat_file);
    insbtv(p);
}

/* Handle choices in the information center. */
int info_menu()
{
    setmbk(catalog);
    setbtv(stat_file);
    if (margc == 0) {
        usrptr->substt = ST_INFO2;
        prfmsg(INFOSHRT);
    /* Original: the same word twice; the main menu takes "exit" and "x". */
    } else if (sameas(margv[0], "x") || sameas(margv[0], "x")) {
        usrptr->substt = ST_MENU;
        prfmsg(FOURMM1, VERSION);
    } else if (sameas(margv[0], "quit")) {
        prfmsg(ADIOS);
        btupmt(usrnum, 0);
        return(0);
    } else if (sameas(margv[0], "help")) {
        if (margc == 1) {
            usrptr->substt = ST_INFO2;
            prfmsg(HLPMAIN);
            prfmsg(INFOSHRT);
        } else {
            usrptr->substt = ST_INFO2;
            show_help(margv[1]);
            prfmsg(INFOSHRT);
        }
    } else if (sameas(margv[0], "1")) {
        usrptr->substt = ST_INFO2;
        if (acqbtv(&stats[usrnum], usaptr, 0)) {
            show_stats();
            prfmsg(INFOSHRT);
        } else {
            prfmsg(INFOSHRT);
        }
    } else if (sameas(margv[0], "2")) {
        show_ranking();
        usrptr->substt = ST_INFO2;
        prfmsg(INFOSHRT);
    } else if (sameas(margv[0], "3")) {
        usrptr->substt = ST_INFO2;
        prfmsg(INFO);
        prfmsg(INFOSHRT);
    } else if (sameas(margv[0], "4")) {
        usrptr->substt = ST_INFO2;
        prfmsg(HLPHELP);
        prfmsg(INFOSHRT);
    } else if (sameas(margv[0], "?")) {
        usrptr->substt = ST_INFO2;
        prfmsg(CNTRMENU);
    } else {
        prf("");
        prfmsg(INFOSHRT);
        usrptr->substt = ST_INFO2;
    }
    return(1);
}

/* Offer the choices available to a player or spectator. */
void play_menu()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        switch (USRCLS(i)) {
        case VACANT:
        case ONLINE:
        case SUPIPG:
            break;
        default:
            if (usrnum != i && players[i].mode != MD_PLAY) {
                list_available();
                return;
            }
        }
    }
    usrptr->substt = ST_MENU;
    prfmsg(NOCHLG);
    prfmsg(FOURSHRT);
}

/* List users who can receive a challenge. */
void list_available()
{
    int i;
    int count;

    setmbk(catalog);
    setbtv(stat_file);
    count = 0;
    if (usaptr->ansifl & ANSON) {
        prf("\r\033[1;35m***\r\033[1;37mCurrent user(s) available: ");
    } else {
        prf("\r***\rCurrent user(s) available: ");
    }
    for (i = 0; i < nterms; i++) {
        switch (USRCLS(i)) {
        case VACANT:
        case ONLINE:
        case SUPIPG:
            break;
        default:
            if (usrnum != i && players[i].mode != MD_PLAY) {
                if (count > 0) {
                    if (usaptr->ansifl & ANSON) {
                        prf("\033[1;37m, ");
                    } else {
                        prf(", ");
                    }
                } else {
                    prf("");
                }
                if (players[i].timer > 0) {
                    prf("%s*", usaptr->ansifl & ANSON ? "\033[0;37m" : "");
                } else {
                    prf("");
                }
                prf("%s", usaptr->ansifl & ANSON ? "\033[1;31m" : "");
                prf("%s", uacoff(i)->userid);
                count++;
            }
        }
    }
    prf("\r");
    usrptr->substt = ST_SELECT;
    prfmsg(SELECT, 2);
}

/* Resolve a challenge request and send it to the selected player. */
void challenge()
{
    static char ending[2];          /* Original: one byte short for "s."     */
    static char name[NAMSIZ];

    setmbk(catalog);
    setmem(ending, sizeof(ending), 0);
    setmem(name, sizeof(name), 0);
    strcpy(ending, ". ");
    if (margc == 0) {
        list_available();
        usrptr->substt = ST_SELECT;
        return;
    }
    if (sameas(margv[0], "x") || sameas(margv[0], "exit")) {
        prfmsg(FOURMM1, VERSION);
        usrptr->substt = ST_MENU;
        return;
    }
    rstrin();
    stzcpy(name, input, NAMSIZ);
    if (!onsys(name)) {
        prfmsg(NOTONSYS, name);
        list_available();
        usrptr->substt = ST_SELECT;
        return;
    }
    if (sameas(input, mystat->userid)) {
        prfmsg(DUMBDUMB);
        list_available();
        usrptr->substt = ST_SELECT;
        return;
    }
    if (our_state() == othusp->state) {
        if (players[othusn].mode == MD_PLAY) {
            prfmsg(ALRDPLY);
            list_available();
            usrptr->substt = ST_SELECT;
            return;
        }
        strcpy(ending, "s.");
        if (players[othusn].timer == 0) {
            if (othusp->flags & NOINJO) {
                prfmsg(USRBUSY, othuap);
                list_available();
                usrptr->substt = ST_SELECT;
                return;
            } else {
                challenge_watcher();
                prfmsg(FOURMM1, VERSION);
                return;
            }
        } else {
            usrptr->substt = ST_MENU;
            prfmsg(TRYAGN, othuap, 2, ending);
            prfmsg(FOURSHRT);
            return;
        }
    }
    if (our_state() != othusp->state) {
        mark_invite(me, othusn, 1);
        setbtv(stat_file);
        if (qeqbtv(othuap, 0)) {
            if (players[othusn].timer == 0) {
                players[othusn].timer = CHLGTIM;
            } else {
                usrptr->substt = ST_MENU;
                prfmsg(TRYAGN, othuap, 2, ending);
                prfmsg(FOURSHRT);
                return;
            }
        } else {
            new_player(othusn);
            players[othusn].timer = CHLGTIM;
        }
        players[othusn].chall = usrnum;
        prfmsg(SENDCHLG, usaptr);
        injoth();
        clrprf();
        prfmsg(CHLGSNT, othuap);
        prfmsg(FOURSHRT);
        usrptr->substt = ST_MENU;
    } else {
        list_available();
        prfmsg(SELECT, 2);
        usrptr->substt = ST_AGAIN;
    }
}

/* Challenge a user who is already watching a game. */
void challenge_watcher()
{
    setmbk(catalog);
    setbtv(stat_file);
    mark_invite(me, othusn, 1);
    players[othusn].timer = CHLGTIM;
    players[othusn].oldstt = othusp->substt;
    setmem(players[othusn].name, NAMSIZ, 0);
    strncpy(players[othusn].name, usaptr->userid, NAMSIZ);
    players[othusn].chall = usrnum;
    othusp->substt = ST_ANSWER;
    btuxmt(othusn, "\r\a");
    btuxct(othusn, 0, "");
    prfmsg(QUIZCHLG, usaptr);
    outprf(othusn);
    clrprf();
    prfmsg(CHLGSNT, othuap);
    usrptr->substt = ST_MENU;
}

/* Resolve the user ID entered at the challenge prompt. */
void pick_player()
{
    setmbk(catalog);
    setbtv(stat_file);
    if (margc == 0) {
        prf("Enter userid to play");
        usrptr->substt = ST_PICK;
        return;
    }
    if (onsys(margv[0])) {
        if (usrnum != othusn) {
            if (me->invite[othusn / 16] && (1 << (othusn % 16))) {
                if (players[othusn].mode != MD_PLAY) {
                    if (new_game(usrnum, othusn) != -1) {
                        start_game(usrnum, othusn, me->game);
                    }
                }
            }
        }
    }
}

/* Assign both players to the game and show the opening board. */
void start_game(int chal, int oppo, int num)
{
    int i;
    int first;
    struct player *p; /* Session record of the challenger. */
    struct player *q; /* Session record of the opponent. */

    p = &players[chal];
    q = &players[oppo];
    setmbk(catalog);
    setbtv(stat_file);
    p->opp = oppo;
    q->opp = chal;
    p->mode = MD_PLAY;
    q->mode = MD_PLAY;
    setmem(games[num].winner, NAMSIZ, 0);
    strcpy(games[num].winner, "none");
    if (our_state() != USR(oppo)->state) {
        USR(oppo)->state = our_state();
    }
    for (i = 0; i < nterms; i++) {
        if (players[i].invite[num / 16] && (1 << (num % 16))) {
            set_invite(i, num, 0);  /* Original: a game, not a channel       */
            players[i].timer = 0;
        }
    }
    for (i = 0; i < nterms; i++) {
        if (players[i].invite[chal / 16] && (1 << (chal % 16))) {
            set_invite(i, chal, 0);
            players[i].timer = 0;
        }
    }
    set_points(oppo, chal, num);
    first = random_to(2);
    switch (first) {
    case 1:
        games[num].turn = chal;
        break;
    case 2:
        games[num].turn = oppo;
        break;
    default:
        games[num].turn = chal;
        break;
    }
    USR(oppo)->substt = ST_PLAY;
    prfmsg(CACCEPT, mystat, mystat);
    outprf(oppo);
    clrprf();
    if (uacoff(oppo)->ansifl & ANSON) {
        ansi_board(num, oppo);
    } else {
        text_board(num, oppo);
    }
    if (games[num].turn == oppo) {
        prfmsg(YOUFIRST, &stats[oppo]);
    } else {
        prfmsg(OTHFIRST, &stats[chal]);
    }
    btupmt(oppo, PROMPT);
    outprf(oppo);
    clrprf();
    prf("");
    prfmsg(NGSTART, &stats[oppo], &stats[chal]);
    for (i = 0; i < nterms; i++) {
        if (i != chal && i != oppo && (players[i].mode == MD_WATCH || players[i].mode == MD_MENU)) {
            outprf(i);
        }
    }
    clrprf();
    usrptr->substt = ST_PLAY;
    prfmsg(OACCEPT, &stats[oppo], &stats[oppo]);
    outprf(chal);
    clrprf();
    if (usaptr->ansifl & ANSON) {
        ansi_board(num, usrnum);
    } else {
        text_board(num, usrnum);
    }
    prf("");
    if (games[num].turn == chal) {
        prfmsg(YOUFIRST, &stats[chal]);
    } else {
        prfmsg(OTHFIRST, &stats[oppo]);
    }
    btupmt(chal, PROMPT);
    outprf(chal);
    clrprf();
    prf("");
}

/* Set the game's point award from the contestants' rankings. */
void set_points(int chal, int oppo, int num)
{
    setmbk(catalog);
    setbtv(stat_file);
    games[num].points = 0;
    switch (stats[chal].rank) {
    case RK_SLACKER:
        games[num].points++;
        break;
    case RK_NOVICE:
        games[num].points += 2;
        break;
    case RK_AMATEUR:
        games[num].points += 5;
        break;
    case RK_APPRENT:
        games[num].points += 7;
        break;
    case RK_EXPERT:
        games[num].points += 15;
        break;
    case RK_MASTER:
        games[num].points += 25;
        break;
    }
    switch (stats[oppo].rank) {
    case RK_SLACKER:
        games[num].points++;
        break;
    case RK_NOVICE:
        games[num].points += 2;
        break;
    case RK_AMATEUR:
        games[num].points += 5;
        break;
    case RK_APPRENT:
        games[num].points += 7;
        break;
    case RK_EXPERT:
        games[num].points += 15;
        break;
    case RK_MASTER:
        games[num].points += 25;
        break;
    }
}

/* Render a game board using ANSI color for the specified channel. */
void ansi_board(int num, int usn)
{
    int row;
    int col;

    setmbk(catalog);
    setbtv(stat_file);
    prf("\r\033[0;37m╒═════════════════════════════════════════╕\r");
    prf("\033[0;37m│\033[44m           \033[1;37m F O U R m a t i o n          \033[0;40;37m│");
    prf("   \033[1;36mGame Arena Number: \033[1;37m%d\r", num + 1);
    prf("\033[0;37m╞═════╤═════╤═════╤═════╤═════╤═════╤═════╡\r");
    for (row = 1; row < NROWS + 1; row++) {
        for (col = 1; col < NCOLS + 1; col++) {
            if (col == 1) {
                prf("\033[0;37m│ ");
            }
            switch (games[num].board[row][col]) {
            case TL_EMPTY:
                prf("\033[1;30m ?  \033[0;37m│ ");
                break;
            case TL_CHAL:
                prf("\033[1;31m X  \033[0;37m│ ");
                break;
            case TL_OPPO:
                prf("\033[1;33m O  \033[0;37m│ ");
                break;
            case TL_CHALWON:
                prf("\033[1;5;31m X  \033[0;37m│ ");
                break;
            case TL_OPPOWON:
                prf("\033[1;5;33m O  \033[0;37m│ ");
                break;
            case TL_EDGE:
                prf("\033[1;37m 9  \033[0;37m│ ");
                break;
            default:
                prf("\033[1;37m *  \033[0;37m│ ");
                break;
            }
        }
        outprf(usn);
        clrprf();
        prf("  ");
        switch (row) {
        case 1:
            prf("\033[1;36mChallenger   (\033[1;31mX\033[1;36m) :\r");
            break;
        case 2:
            prf("\033[1;36m>\033[1;31m %s \033[1;36m<\r", &stats[games[num].chal]);
            break;
        case 3:
            prf("\033[1;36mOpponent     (\033[1;33mO\033[1;36m) :\r");
            break;
        case 4:
            prf("\033[1;36m>\033[1;33m %s \033[1;36m<\r", &stats[games[num].oppo]);
            break;
        case 5:
            prf("\033[1;36mCurrent turn     :\r");
            break;
        case 6:
            prf("\033[1;37m> %s <\r", &stats[games[num].turn]);
            break;
        case 7:
            prf("\033[1;36mLast move made by:\r");
            break;
        case 8:
            if (games[num].col == 0) {
                prf("\033[1;35m< NO MOVES MADE YET >\r");
            } else {
                prf("\033[1;37m> %s <\r", &games[num]);
            }
            break;
        default:
            prf("\r");
            break;
        }
    }
    prf("\033[0;37m╞═════╪═════╪═════╪═════╪═════╪═════╪═════╡");
    prf("   ");
    if (games[num].col == 0) {
        prf("\r");
    } else {
        prf("\033[1;36mStacked at column: \033[1;37m%d\r", games[num].col);
    }
    prf("\033[0;37m│\033[0;31m  1\033[0;37m  │\033[0;31m  2\033[0;37m  │\033[0;31m  3\033[0;37m  │\033[0;31m  4\033[0;37m  │\033[0;31m  5\033[0;37m  │\033[0;31m  6\033[0;37m  │\033[0;31m  7\033[0;37m  │\r");
    prf("\033[0;37m╘═════╧═════╧═════╧═════╧═════╧═════╧═════╛\033[1;36m\r\r");
    outprf(usn);
    clrprf();
    prf("");
}

/* Render the game board without ANSI color. */
void text_board(int num, int usn)
{
    int row;
    int col;

    setmbk(catalog);
    setbtv(stat_file);
    prf("\r            F O U R m a t i o n");
    prf("               Game Arena Number: %d\r", num + 1);
    prf("-------------------------------------------\r");
    for (row = 1; row < NROWS + 1; row++) {
        for (col = 1; col < NCOLS + 1; col++) {
            if (col == 1) {
                prf("| ");
            }
            switch (games[num].board[row][col]) {
            case TL_EMPTY:
                prf(" ?  | ");
                break;
            case TL_CHAL:
                prf(" X  | ");
                break;
            case TL_OPPO:
                prf(" O  | ");
                break;
            case TL_CHALWON:
                prf(" X  | ");
                break;
            case TL_OPPOWON:
                prf(" O  | ");
                break;
            case TL_EDGE:
                prf(" 9  | ");
                break;
            default:
                prf(" *  | ");
                break;
            }
        }
        outprf(usn);
        clrprf();
        prf("  ");
        switch (row) {
        case 1:
            prf("Challenger   (X) :\r");
            break;
        case 2:
            prf("< %s >\r", &stats[games[num].chal]);
            break;
        case 3:
            prf("Opponent     (O) :\r");
            break;
        case 4:
            prf("< %s >\r", &stats[games[num].oppo]);
            break;
        case 5:
            prf("Current turn     :\r");
            break;
        case 6:
            prf("< %s >\r", &stats[games[num].turn]);
            break;
        case 7:
            prf("Last move made by:\r");
            break;
        case 8:
            if (games[num].col == 0) {
                prf("< NO MOVES MADE YET >\r");
            } else {
                prf("< %s >\r", &games[num]);
            }
            break;
        default:
            prf("\r");
            break;
        }
    }
    prf("-------------------------------------------");
    prf("   ");
    if (games[num].col == 0) {
        prf("\r");
    } else {
        prf("Stacked at column: %d\r", games[num].col);
    }
    prf("   1     2     3     4     5     6     7    \r\r");
    outprf(usn);
    clrprf();
    prf("");
}

/* Find an unused game slot. */
int free_game()
{
    int i;

    for (i = 0; i < max_games; i++) {
        if (games[i].chal == -1) {
            return(i);
        }
    }
    return(-1);
}

/* Reserve a slot for two players and initialize its board. */
int new_game(int chal, int oppo)
{
    int num;
    int row;
    int col;

    if ((num = free_game()) != -1) {
        games[num].dir = 0;
        games[num].row = 0;
        games[num].col = 0;
        /* Column 8 is column 0 of the next row: both are the edge. */
        for (row = 0; row <= 9; row++) {
            for (col = 0; col <= 8; col++) {
                games[num].board[row][col] = TL_EMPTY;
            }
        }
        row = 0;
        for (col = 0; col <= 8; col++) {
            games[num].board[row][col] = TL_EDGE;
        }
        row = 9;
        for (col = 0; col <= 8; col++) {
            games[num].board[row][col] = TL_EDGE;
        }
        col = 0;
        for (row = 0; row <= 9; row++) {
            games[num].board[row][col] = TL_EDGE;
        }
        col = 8;
        for (row = 0; row <= 9; row++) {
            games[num].board[row][col] = TL_EDGE;
        }
        players[chal].game = num;
        players[oppo].game = num;
        games[num].chal = oppo;
        games[num].oppo = chal;
    } else {
        prfmsg(OUTOFGMS);
        prfmsg(FOURMM1, VERSION);
        USR(oppo)->substt = ST_MENU;
        USR(chal)->substt = ST_MENU;
        outprf(oppo);
        return(-1);
    }
    return(1);
}

/* Queue the information text. This routine has no callers. */
void show_info()
{
    setmbk(catalog);
    setbtv(stat_file);
    prfmsg(INFO);
}

/* List games available to watch. */
void list_games()
{
    int i;
    int count;

    setmbk(catalog);
    setbtv(stat_file);
    count = 0;
    for (i = 0; i < max_games; i++) {
        if (games[i].chal != -1) {
            count++;
        }
    }
    if (count > 0) {
        if (count == 1) {
            prf("\rThere is currently %d game in progress\r", count);
            prfmsg(GAMEDISP);
        } else {
            prf("\rThere are currently %d games in progress\r", count);
            prfmsg(GAMEDISP);
        }
    } else {
        prfmsg(NOGAMES);
        prfmsg(FOURSHRT);
        return;
    }
    for (i = 0; i < max_games; i++) {
        if (games[i].chal != -1) {
            prf("\033[0;31m %-3d\033[0;32m   ...\033[1;31m %-30s\033[1;35m vs.\033[1;33m  %-30s\r", i + 1, &stats[games[i].chal], &stats[games[i].oppo]);
        }
    }
    usrptr->substt = ST_WATCH;
    prfmsg(WHCHONE);
}

/* Attach the caller to the selected game as a spectator. */
void watch_game()
{
    int num;

    setmbk(catalog);
    setbtv(stat_file);
    num = atol(margv[0]);
    if (margc != 0) {
        if (sameas(margv[0], "x") || sameas(margv[0], "q")) {
            usrptr->substt = ST_MENU;
            prfmsg(FOURSHRT);
            return;
        }
        if (sameto(margv[0], "help")) {
            if (margc == 1) {
                usrptr->substt = ST_WATCH;
                prfmsg(HLPMAIN);
                prf("Press Enter to continue\r");
            } else {
                usrptr->substt = ST_WATCH;
                show_help(margv[1]);
            }
            return;
        }
        if (num > 0 && num < max_games + 1) {
            if (games[num - 1].chal != -1) {
                me->game = num - 1;
                me->mode = MD_WATCH;
                if (usaptr->ansifl & ANSON) {
                    ansi_board(num - 1, usrnum);
                } else {
                    text_board(num - 1, usrnum);
                }
                outprf(usrnum);
                clrprf();
                prfmsg(WATCHIN, mystat);
                outprf(games[me->game].chal);
                outprf(games[me->game].oppo);
                tell_watchers();
                usrptr->substt = ST_PLAY;
                return;
            } else {
                prf("\r***\rThat game is not underway now!  Try again...\r");
            }
        } else {
            prf("\r***\rYou have entered an invalid selection!  Try again...\r");
        }
    }
    list_games();
}

/* Display the games currently in progress. */
void show_games()
{
    int i;
    int count;

    count = 0;
    setmbk(catalog);
    setbtv(stat_file);
    btupmt(usrnum, 0);
    for (i = 0; i < max_games; i++) {
        if (games[i].chal != -1) {
            count++;
        }
    }
    if (count != 0) {
        if (count == 1) {
            prf("\rThere is currently %d game in progress\r", count);
            prfmsg(GAMEDISP);
        } else {
            prf("\rThere are currently %d games in progress\r", count);
            prfmsg(GAMEDISP);
        }
    } else {
        prfmsg(NOGAMES);
        return;
    }
    for (i = 0; i < max_games; i++) {
        if (games[i].chal != -1) {
            prf("\033[0;31m %-3d\033[0;32m   ...\033[1;31m %-30s\033[1;35m vs.\033[1;33m  %-30s\r", i + 1, &stats[games[i].chal], &stats[games[i].oppo]);
        }
    }
    btupmt(usrnum, PROMPT);
    prf("\033[0;1;36m\r");
}

/* Handle moves, messages, and spectator commands at the board. */
void play_input()
{
    int num;
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    num = atol(margv[0]);
    if (margc == 0) {
        usrptr->substt = ST_PLAY;
        whose_turn();
        return;
    }
    if (sameas(margv[0], "exit") || sameas(margv[0], "x")) {
        if (me->mode == MD_PLAY) {
            prfmsg(ESCAPE, mystat);
            tell_game();
            usrptr->substt = ST_PLAY;
            prfmsg(NOEXIT);
            return;
        }
        prfmsg(LEFTGAME, mystat);
        tell_game();
        usrptr->substt = ST_MENU;
        prfmsg(FOURMM1, VERSION);
        return;
    }
    if (sameto(margv[0], "points") || sameas(margv[0], "score")) {
        usrptr->substt = ST_PLAY;
        prfmsg(YOURPNTS, mystat->points);
        return;
    }
    if (sameto(margv[0], "display")) {
        usrptr->substt = ST_PLAY;
        show_board();
        return;
    }
    if (sameto(margv[0], "rank") || sameto(margv[0], "best") || sameto(margv[0], "top")) {
        usrptr->substt = ST_PLAY;
        show_ranking();
        return;
    }
    if (sameto(margv[0], "check") || sameas(margv[0], "/c")) {
        if (margc == 1) {
            usrptr->substt = ST_PLAY;
            prfmsg(HLPCHCK);
            return;
        }
        if (!onsys(margv[1])) {
            usrptr->substt = ST_PLAY;
            prfmsg(USRNOTON);
            return;
        }
        usrptr->substt = ST_PLAY;
        check_player(othusn);
        return;
    }
    if (sameto(margv[0], "status") || sameas(margv[0], "s")) {
        usrptr->substt = ST_PLAY;
        if (acqbtv(&stats[usrnum], usaptr, 0)) {
            show_stats();
        }
        return;
    }
    if (sameto(margv[0], "scan") || sameas(margv[0], "/s")) {
        usrptr->substt = ST_PLAY;
        scan_players();
        return;
    }
    if (sameto(margv[0], "value") || sameas(margv[0], "v")) {
        usrptr->substt = ST_PLAY;
        prfmsg(PNTYLD, games[me->game].points);
        return;
    }
    if (sameto(margv[0], "games")) {
        usrptr->substt = ST_PLAY;
        show_games();
        return;
    }
    if (sameas(margv[0], "?")) {
        usrptr->substt = ST_PLAY;
        prfmsg(HLPCMDS);
        return;
    }
    if (sameas(margv[0], "/j") || sameto(margv[0], "jump")) {
        if (margc > 1 && me->mode == MD_WATCH) {
            num = atol(margv[1]);
        } else if (me->mode == MD_PLAY) {
            usrptr->substt = ST_PLAY;
            prfmsg(NOJMPPLY);
            return;
        } else {
            usrptr->substt = ST_PLAY;
            prfmsg(HLPJUMP);
            return;
        }
        if (num > 0 && num < max_games + 1) {
            if (games[num - 1].chal != -1) {
                if (me->game != num - 1) {
                    prfmsg(WTCHJUMP, mystat, num);
                    for (i = 0; i < nterms; i++) {
                        if (our_state() == USR(i)->state && USR(i)->substt == ST_PLAY
                            && players[i].game == me->game && usrnum != i) {
                            outprf(i);
                        }
                    }
                    clrprf();
                    me->game = num - 1;
                    me->mode = MD_WATCH;
                    prfmsg(JUMPDONE, mystat, num);
                    if (usaptr->ansifl & ANSON) {
                        ansi_board(num - 1, usrnum);
                    } else {
                        text_board(num - 1, usrnum);
                    }
                    outprf(usrnum);
                    clrprf();
                    prfmsg(WATCHIN, mystat);
                    outprf(games[me->game].chal);
                    outprf(games[me->game].oppo);
                    tell_watchers();
                    usrptr->substt = ST_PLAY;
                    return;
                }
                prfmsg(SILLY);
                usrptr->substt = ST_PLAY;
                return;
            }
            prf("\r***\rThat game is not underway now!  Try again...\r");
            usrptr->substt = ST_PLAY;
            return;
        }
        usrptr->substt = ST_PLAY;
        prf("\r***\rYou have entered an invalid selection!  Try again...\r");
        return;
    }
    if (sameto(margv[0], "help")) {
        if (margc == 1) {
            usrptr->substt = ST_PLAY;
            prfmsg(HLPMAIN);
            return;
        }
        show_help(margv[1]);
        usrptr->substt = ST_PLAY;
        return;
    }
    if (margv[0][0] == '/' && strlen(margv[0]) > 1) {
        if (margc > 1) {
            usrptr->substt = ST_PLAY;
            whisper();
            return;
        }
        usrptr->substt = ST_PLAY;
        prf("Now what am I supposed to do with '%s'?\r", margv[0] + 1);
        return;
    }
    if (num > 0 && num < 8) {
        if (games[me->game].turn == usrnum) {
            drop_tile(num);
            return;
        }
        if (me->mode == MD_PLAY) {
            prfmsg(NOTTURN, &stats[me->opp], uacoff(me->opp)->sex == 'M' ? "his" : "her");
            return;
        }
        prfmsg(JAFO, &stats[games[me->game].turn], uacoff(games[me->game].turn)->sex == 'M' ? "his" : "her");
        return;
    }
    rstrin();
    say();
    usrptr->substt = ST_PLAY;
}

/* Check a channel's availability for a challenge. */
void check_player(int usn)
{
    char rank[20]; /* Display text for the user's rank. */

    setmbk(catalog);
    setbtv(stat_file);
    setmem(rank, sizeof(rank), 0);
    if (acqbtv(&tmp_stat, &stats[usn], 0)) {
        switch (tmp_stat.rank) {
        case RK_SLACKER:
            strcpy(rank, "Slacker");
            break;
        case RK_NOVICE:
            strcpy(rank, "Novice");
            break;
        case RK_AMATEUR:
            strcpy(rank, "Amateur");
            break;
        case RK_APPRENT:
            strcpy(rank, "Aprentice");
            break;
        case RK_EXPERT:
            strcpy(rank, "Expert");
            break;
        case RK_MASTER:
            strcpy(rank, "Master");
            break;
        default:
            strcpy(rank, "WAY OFF!");
            break;
        }
        prfmsg(YOURSTAT, rank, &tmp_stat, tmp_stat.wins, tmp_stat.losses, tmp_stat.ties,
               tmp_stat.wins + tmp_stat.losses + tmp_stat.ties, tmp_stat.points);
    } else {
        prfmsg(FOURPNF, usn);
    }
}

/* Display players and spectators currently in the module. */
void scan_players()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    btupmt(usrnum, 0);
    prfmsg(FOURSCAN);
    for (i = 0; i < nterms; i++) {
        if (our_state() == USR(i)->state) {
            prf("%-30s ...  ", &stats[i]);
            switch (USR(i)->substt) {
            case ST_PLAY:
                if (players[i].mode == MD_PLAY) {
                    prf("Playing in game number %d", players[i].game + 1);
                } else if (players[i].mode == MD_WATCH) {
                    prf("Watching game number %d", players[i].game + 1);
                }
                break;
            default:
                if (players[i].mode == MD_MENU) {
                    prf("Not playing or watching a game");
                } else {
                    prf("In game FOURmation");
                }
                break;
            }
            prf("\r");
        }
    }
    if (usaptr->ansifl & ANSON) {
        prf("\033[0;1;36m\r");
    } else {
        prf("\r");
    }
    btupmt(usrnum, PROMPT);
}

/* Redraw the current game using the caller's terminal settings. */
void show_board()
{
    char tile[1];                   /* Original: one byte short for "X"      */

    setmbk(catalog);
    setbtv(stat_file);
    setmem(tile, sizeof(tile), 0);
    if (usaptr->ansifl & ANSON) {
        ansi_board(me->game, usrnum);
    } else {
        text_board(me->game, usrnum);
    }
    if (me->mode == MD_PLAY) {
        if (games[me->game].chal == usrnum) {
            strcpy(tile, "X");
        } else {
            strcpy(tile, "O");
        }
        if (games[me->game].turn == usrnum) {
            prfmsg(PLSMOVE, mystat, tile);
        } else {
            prfmsg(PLSHOLD, &stats[me->opp]);
        }
    } else {
        prfmsg(WHOSTURN, me->game + 1, &stats[games[me->game].turn]);
    }
}

/* Route a player's chat text to the appropriate audience. */
void say()
{
    int i;
    int count;

    count = 0;
    setmbk(catalog);
    if (!hasmkey(TLKFOUR)) {
        prfmsg(NOTALK);
        return;
    }
    for (i = 0; i < nterms; i++) {
        if (our_state() == USR(i)->state && usrnum != i && USR(i)->substt == ST_PLAY
            && players[i].game == me->game) {
            count++;
            name_rank(usrnum);
            prfmsg(FOURFROM, me->rank, mystat, margv[0]);
            outprf(i);
        }
    }
    clrprf();
    prf("");
    if (count > 0) {
        if (show_sent == 1) {
            if (usaptr->ansifl & ANSON) {
                prf("\033[1;35m***\033[0;37m message sent\033[1;35m ***\033[1;36m\r");
            } else {
                prf("*** message sent ***\r");
            }
            outprf(usrnum);
            clrprf();
            prf("");
        }
    } else {
        switch (next_answer) {
        case 0:
            prfmsg(FRSLF1);
            next_answer++;
            break;
        case 1:
            prfmsg(FRSLF2);
            next_answer++;
            break;
        case 2:
            prfmsg(FRSLF3);
            next_answer++;
            break;
        case 3:
            prfmsg(FRSLF4);
            next_answer++;
            break;
        case 4:
            prfmsg(FRSLF5);
            next_answer++;
            break;
        case 5:
            prfmsg(FRSLF6);
            next_answer++;
            break;
        case 6:
            prfmsg(FRSLF7);
            next_answer++;
            break;
        case 7:
            prfmsg(FRSLF8);
            next_answer++;
            break;
        case 8:
            prfmsg(FRSLF9);
            next_answer++;
            break;
        case 9:
            prfmsg(FRSLF10);
            next_answer = 0;
            break;
        default:
            prfmsg(FRSLF1);
            next_answer = 1;
            break;
        }
    }
    clrprf();
    prf("");
}

/* Display the help entry for the requested topic. */
void show_help(char *topic)
{
    setmbk(catalog);
    setbtv(stat_file);
    if (sameto(topic, "board")) {
        prfmsg(HLPBRD);
    } else if (sameto(topic, "check")) {
        prfmsg(HLPCHCK);
    } else if (sameto(topic, "commands")) {
        prfmsg(HLPCMDS);
    } else if (sameto(topic, "display")) {
        prfmsg(HLPDISP);
    } else if (sameto(topic, "exit")) {
        prfmsg(HLPEXIT);
    } else if (sameto(topic, "game") || sameto(topic, "rules")) {
        prfmsg(HLPGAME);
    } else if (sameto(topic, "help") || sameas(topic, "?")) {
        prfmsg(HLPHELP);
    } else if (sameto(topic, "jump")) {
        prfmsg(HLPJUMP);
    } else if (sameto(topic, "points") || sameto(topic, "score") || sameto(topic, "value") || sameto(topic, "yield")) {
        prfmsg(HLPPNTS);
    } else if (sameto(topic, "rank") || sameto(topic, "master")) {
        prfmsg(HLPRANK);
    } else if (sameto(topic, "strategy")) {
        prfmsg(HLPSTRAT);
    } else if (sameto(topic, "ties")) {
        prfmsg(HLPTIE);
    } else if (sameto(topic, "tiles") || sameto(topic, "stacking")) {
        prfmsg(HLPTILES);
    } else {
        prfmsg(NOHELP, topic);
    }
}

/* Find the lowest empty row in a column and play the tile there. */
void drop_tile(int col)
{
    int full; /* Number of unavailable cells in the top row. */
    int i;
    int row;

    setmbk(catalog);
    setbtv(stat_file);
    full = 0;
    for (i = 0; i < 8; i++) {
        if (games[me->game].board[1][i] != TL_EMPTY) {
            full++;
        }
    }
    if (full >= 8) {
        players[me->opp].idle = 0;
        me->idle = 0;
        tie_game();
        return;
    }
    if (games[me->game].board[1][col] != TL_EMPTY) {
        usrptr->substt = ST_PLAY;
        prfmsg(NOMOVE, col);
        return;
    }
    players[me->opp].idle = 0;
    me->idle = 0;
    for (row = 9; row > 0; row--) {
        if (games[me->game].board[row][col] == TL_EMPTY) {
            if (games[me->game].chal == usrnum) {
                games[me->game].board[row][col] = TL_CHAL;
                place_tile(row, col, TL_CHAL, me->game);
            } else {
                games[me->game].board[row][col] = TL_OPPO;
                place_tile(row, col, TL_OPPO, me->game);
            }
            return;
        }
    }
}

/* Record a move and test the board for a win or a tie. */
void place_tile(int row, int col, int tile, int num)
{
    int count[NDIRS]; /* Length of a potential winning line in each direction. */
    char mark[2];
    int i;
    int dir;

    setmbk(catalog);
    setbtv(stat_file);
    setmem(games[me->game].winner, NAMSIZ, 0);
    strcpy(games[me->game].winner, mystat->userid);
    for (i = 0; i < NDIRS; i++) {
        count[i] = 0;
    }
    dir = DR_FALLING;
    for (i = 1; i < 4 && games[num].board[row - i][col - i] == tile; i++) {
        count[dir]++;
    }
    dir = DR_ACROSS;
    for (i = 1; i < 4 && games[num].board[row][col - i] == tile; i++) {
        count[dir]++;
    }
    dir = DR_RISING;
    for (i = 1; i < 4 && games[num].board[row + i][col - i] == tile; i++) {
        count[dir]++;
    }
    dir = DR_DOWN;
    for (i = 1; i < 4 && games[num].board[row + i][col] == tile; i++) {
        count[dir]++;
    }
    dir = DR_FALLING;
    for (i = 1; i < 4 && games[num].board[row + i][col + i] == tile; i++) {
        count[dir]++;
    }
    dir = DR_ACROSS;
    for (i = 1; i < 4 && games[num].board[row][col + i] == tile; i++) {
        count[dir]++;
    }
    dir = DR_RISING;
    for (i = 1; i < 4 && games[num].board[row - i][col + i] == tile; i++) {
        count[dir]++;
    }
    games[num].row = row;
    games[num].col = col;
    for (i = 1; i < NDIRS; i++) {
        if (count[i] > 2) {
            games[num].dir = i;
            win_game();
            return;
        }
    }
    games[me->game].turn = me->opp;
    if (games[num].chal == usrnum) {
        strcpy(mark, "O");
    } else {
        strcpy(mark, "X");
    }
    if (uacoff(me->opp)->ansifl & ANSON) {
        ansi_board(me->game, me->opp);
    } else {
        text_board(me->game, me->opp);
    }
    outprf(me->opp);
    clrprf();
    prfmsg(YOURTURN, mystat, usaptr->sex == 'M' ? "his" : "her", col, mark);
    btupmt(me->opp, PROMPT);
    outprf(me->opp);
    clrprf();
    show_watchers();
    prfmsg(NEXTTURN, mystat, usaptr->sex == 'M' ? "his" : "her", col, &stats[me->opp]);
    tell_watchers();
    if (usaptr->ansifl & ANSON) {
        ansi_board(me->game, usrnum);
    } else {
        text_board(me->game, usrnum);
    }
    btupmt(usrnum, PROMPT);
    prfmsg(TURNOVER, mystat, col, &stats[me->opp]);
    usrptr->substt = ST_PLAY;
    outprf(usrnum);
    clrprf();
    prf("");
}

/* Announce a draw, update both records, and release the game. */
void tie_game()
{
    int i;
    int j;
    int num;

    setmbk(catalog);
    setbtv(stat_file);
    mystat->ties++;
    stats[me->opp].ties++;
    num = me->game;
    if (acqbtv(&tmp_stat, mystat, 0)) {
        updbtv(&stats[usrnum]);
    }
    if (acqbtv(&tmp_stat, &stats[me->opp], 0)) {
        updbtv(&stats[me->opp]);
    }
    prfmsg(TIEGAME);
    if (uacoff(me->opp)->ansifl & ANSON) {
        ansi_board(me->game, me->opp);
    } else {
        text_board(me->game, me->opp);
    }
    prfmsg(FOURSHRT);
    for (i = 0; i < nterms; i++) {
        if (our_state() == USR(i)->state && USR(i)->substt == ST_PLAY && players[i].game == num) {
            players[i].chall = -1;
            players[i].opp = -1;
            players[i].game = -1;
            if (players[i].mode == MD_PLAY) {
                for (j = 0; j < nterms; j++) {
                    set_invite(i, j, 0);
                    set_invite(j, i, 0);
                }
                players[i].timer = 0;
            }
            players[i].mode = MD_MENU;
            USR(i)->substt = ST_MENU;
            outprf(i);
        }
    }
    clrprf();
}

/* Broadcast buffered output to everyone in FOURmation. No callers remain. */
void tell_all()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        if (our_state() == USR(i)->state) {
            outprf(i);
        }
    }
    clrprf();
}

/* Send buffered output to everyone else watching or playing this game. */
void tell_game()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        if (usrnum != i && players[i].game == me->game && our_state() == USR(i)->state
            && USR(i)->substt == ST_PLAY) {
            outprf(i);
        }
    }
    clrprf();
    prf("");
}

/* List the spectators watching the current game. */
void show_watchers()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        if (games[me->game].chal != i && games[me->game].oppo != i && our_state() == USR(i)->state
            && USR(i)->substt == ST_PLAY && players[i].game == me->game && players[i].mode == MD_WATCH) {
            if (uacoff(i)->ansifl & ANSON) {
                ansi_board(me->game, i);
            } else {
                text_board(me->game, i);
            }
            outprf(i);
        }
    }
    clrprf();
    prf("");
}

/* Send buffered output to spectators of the current game. */
void tell_watchers()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        if (games[me->game].chal != i && games[me->game].oppo != i && our_state() == USR(i)->state
            && USR(i)->substt == ST_PLAY && players[i].game == me->game && players[i].mode == MD_WATCH
            && usrnum != i) {
            outprf(i);
        }
    }
    clrprf();
    prf("");
}

/* Award the winner's points, save both records, and end the game. */
void win_game()
{
    setmbk(catalog);
    setbtv(stat_file);
    mystat->wins++;
    stats[me->opp].losses++;
    mystat->points += games[me->game].points;
    set_rank(usrnum);
    name_rank(usrnum);
    set_rank(me->opp);
    name_rank(me->opp);
    if (acqbtv(&tmp_stat, mystat, 0)) {
        updbtv(&stats[usrnum]);
    }
    if (acqbtv(&tmp_stat, &stats[me->opp], 0)) {
        updbtv(&stats[me->opp]);
    }
    mark_row();
    name_rank(me->opp);
    prfmsg(DEFEAT, mystat);
    outprf(me->opp);
    clrprf();
    if (uacoff(me->opp)->ansifl & ANSON) {
        ansi_board(me->game, me->opp);
    } else {
        text_board(me->game, me->opp);
    }
    prfmsg(FOURSHRT);
    outprf(me->opp);
    clrprf();
    prfmsg(ANNOUNCE, &stats[me->opp], mystat);
    show_watchers();
    clear_watchers();
    name_rank(usrnum);
    outprf(usrnum);
    prfmsg(YOUWON, mystat, &stats[me->opp]);
    outprf(usrnum);
    if (usaptr->ansifl & ANSON) {
        ansi_board(me->game, usrnum);
    } else {
        text_board(me->game, usrnum);
    }
    prfmsg(FOURSHRT);
    games[me->game].chal = -1;
    games[me->game].oppo = -1;
    games[me->game].turn = -1;
    games[me->game].points = 0;
    me->mode = MD_MENU;
    players[me->opp].mode = MD_MENU;
    me->timer = 0;
    players[me->opp].timer = 0;
    me->game = -1;
    players[me->opp].game = -1;
    mark_invite(me, me->opp, 0);
    set_invite(me->opp, usrnum, 0);
    usrptr->substt = ST_MENU;
    USR(me->opp)->substt = ST_MENU;
    btupmt(usrnum, PROMPT);
    btupmt(me->opp, PROMPT);
    players[me->opp].opp = -1;
    me->opp = -1;
}

/* Concede a game on behalf of the specified channel. */
void forfeit(int usn)
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    stats[players[usn].opp].wins++;
    stats[usn].losses++;
    stats[players[usn].opp].points += games[players[usn].game].points;
    if (acqbtv(&tmp_stat, &stats[usn], 0)) {
        updbtv(&stats[usn]);
    }
    if (acqbtv(&tmp_stat, &stats[players[usn].opp], 0)) {
        updbtv(&stats[players[usn].opp]);
    }
    games[players[usn].game].chal = -1;
    games[players[usn].game].oppo = -1;
    games[players[usn].game].turn = -1;
    games[players[usn].game].points = 0;
    players[players[usn].opp].mode = MD_MENU;
    players[usn].mode = MD_MENU;
    players[players[usn].opp].timer = 0;
    players[usn].timer = 0;
    for (i = 0; i < nterms; i++) {
        set_invite(players[usn].opp, i, 0);
        set_invite(i, players[usn].opp, 0);
        set_invite(usn, i, 0);
        set_invite(i, usn, 0);
    }
}

/* Set the display name for the player's numeric rank. */
void name_rank(int usn)
{
    setmem(players[usn].rank, RNKSIZ, 0);
    switch (stats[usn].rank) {
    case RK_SLACKER:
        strcpy(players[usn].rank, "Slacker");
        break;
    case RK_NOVICE:
        strcpy(players[usn].rank, "Novice");
        break;
    case RK_AMATEUR:
        strcpy(players[usn].rank, "Amateur");
        break;
    case RK_APPRENT:
        strcpy(players[usn].rank, "Aprentice");
        break;
    case RK_EXPERT:
        strcpy(players[usn].rank, "Expert");
        break;
    case RK_MASTER:
        strcpy(players[usn].rank, "Master");
        break;
    default:
        strcpy(players[usn].rank, "WAY OFF!");
        break;
    }
    return;
}

/* Recalculate a player's rank from the statistics record. */
void set_rank(int usn)
{
    int wins; /* Wins used in calculating the displayed rank. */
    int losses; /* Losses used in calculating the displayed rank. */
    int points; /* Score used in calculating the displayed rank. */

    setbtv(stat_file);
    wins = stats[usn].wins;
    losses = stats[usn].losses;
    points = stats[usn].points;
    players[usn].ranked = 1;
    /* Original: every score from 100 up ends in the second branch, so nobody
       gets beyond RK_AMATEUR. */
    if (points < 100) {
        stats[usn].rank = RK_NOVICE;
    } else if (points >= 100) {
        if (wins > losses) {
            stats[usn].rank = RK_AMATEUR;
        } else {
            stats[usn].rank = RK_SLACKER;
        }
    } else if (points >= 1000) {
        if (wins > losses) {
            stats[usn].rank = RK_APPRENT;
        } else {
            stats[usn].rank = RK_SLACKER;
        }
    } else if (points >= 5000) {
        if (wins > losses) {
            stats[usn].rank = RK_EXPERT;
        } else {
            stats[usn].rank = RK_SLACKER;
        }
    } else if (points >= 10000) {
        if (wins > losses) {
            stats[usn].rank = RK_MASTER;
        } else {
            stats[usn].rank = RK_SLACKER;
        }
    }
    if (acqbtv(&tmp_stat, &stats[usn], 0)) {
        updbtv(&stats[usn]);
    }
}

/* Return spectators to the menu when the game ends. */
void clear_watchers()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        if (USR(i)->substt == ST_PLAY && our_state() == USR(i)->state && players[i].mode == MD_WATCH
            && players[i].game == me->game) {
            players[i].mode = MD_MENU;
            prfmsg(FOURSHRT);
            USR(i)->substt = ST_MENU;
            outprf(i);
        }
    }
    clrprf();
    prf("");
}

/* Handle the response to an outstanding challenge. */
void answer_challenge()
{
    setmbk(catalog);
    setbtv(stat_file);
    if (margc == 0) {
        prfmsg(REQUIZ, &stats[me->chall]);
        usrptr->substt = ST_ANSWER;
    } else if (sameto(margv[0], "yes")) {
        if (players[me->chall].mode == MD_PLAY) {
            prfmsg(TOOLATE, &stats[me->chall], mystat);
            usrptr->substt = ST_MENU;
            set_invite(me->chall, usrnum, 0);
            me->chall = -1;
            me->timer = 0;
            prfmsg(FOURSHRT);
            return;
        }
        if (our_state() != USR(me->chall)->state) {
            if (USR(me->chall)->flags & NOINJO) {
                prfmsg(USRBUSY, &stats[me->chall]);
                USR(usrnum)->substt = me->oldstt;
                return;
            }
            prfmsg(OPPORDY, mystat);
            outprf(me->chall);
            clrprf();
            prfmsg(CHALPGD, &stats[me->chall], uacoff(me->chall)->sex == 'M' ? "his" : "her",
                   &stats[me->chall], uacoff(me->chall)->sex == 'M' ? "his" : "her");
            USR(usrnum)->substt = me->oldstt;
            mark_invite(me, me->chall, 1);
            players[me->chall].timer = CHLGTIM;
            return;
        }
        if (new_game(usrnum, me->chall) != -1) {
            start_game(usrnum, me->chall, me->game);
        } else {
            prfmsg(REQUIZ, &stats[me->chall]);
            usrptr->substt = ST_ANSWER;
        }
    } else if (sameto(margv[0], "no")) {
        if (me->mode == MD_WATCH) {
            prf("\rOk...sorry to have bothered you.\r");
            usrptr->substt = me->oldstt;
            set_invite(me->chall, usrnum, 0);
        } else {
            prf("\rOk...the game will be cancelled.  Returning to menu...\r");
            prfmsg(FOURMM1, VERSION);
            me->mode = MD_MENU;
            set_invite(me->chall, usrnum, 0);
            usrptr->substt = ST_MENU;
        }
    } else {
        prfmsg(NOCMPRND);
        prfmsg(REQUIZ, me);
        usrptr->substt = ST_ANSWER;
    }
}

/* Read the statistics file and display the requested rankings. */
void show_ranking()
{
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    btupmt(usrnum, 0);
    if (ahibtv(&tmp_stat, 1) == 1) {
        if (tmp_stat.points > 0) {
            prfmsg(FRANKH);
            prfmsg(FRANKT);
            outprf(usrnum);
            clrprf();
            prf("\033[1;37m%-30s\033[0;37m...     ", &tmp_stat);
            switch (tmp_stat.rank) {
            case RK_SLACKER:
                prf("\033[1;35m%-9s", "Slacker");
                break;
            case RK_NOVICE:
                prf("\033[1;35m%-9s", "Novice");
                break;
            case RK_AMATEUR:
                prf("\033[1;35m%-9s", "Amateur");
                break;
            case RK_APPRENT:
                prf("\033[1;35m%-9s", "Aprentice");
                break;
            case RK_EXPERT:
                prf("\033[1;35m%-9s", "Expert");
                break;
            case RK_MASTER:
                prf("\033[1;35m%-9s", "Master");
                break;
            default:
                prf("ERROR");
                break;
            }
            prf("\033[1;32m %-4d\033[1;31m  %-4d\033[1;33m  %-4d\033[1;36m   %-5d\r", tmp_stat.wins, tmp_stat.losses, tmp_stat.ties, tmp_stat.points);
            for (i = 0; i < 9; i++) {
                if (qprbtv()) {
                    gcrbtv(&tmp_stat, 1);
                    if (tmp_stat.points > 0) {
                        prf("\033[1;37m%-30s...     ", &tmp_stat);
                        switch (tmp_stat.rank) {
                        case RK_SLACKER:
                            prf("\033[1;35m%-9s", "Slacker");
                            break;
                        case RK_NOVICE:
                            prf("\033[1;35m%-9s", "Novice");
                            break;
                        case RK_AMATEUR:
                            prf("\033[1;35m%-9s", "Amateur");
                            break;
                        case RK_APPRENT:
                            prf("\033[1;35m%-9s", "Aprentice");
                            break;
                        case RK_EXPERT:
                            prf("\033[1;35m%-9s", "Expert");
                            break;
                        case RK_MASTER:
                            prf("\033[1;35m%-9s", "Master");
                            break;
                        default:
                            prf("ERROR");
                            break;
                        }
                        prf("\033[1;32m %-4d\033[1;31m  %-4d\033[1;33m  %-4d\033[1;36m   %-5d\r", tmp_stat.wins, tmp_stat.losses, tmp_stat.ties, tmp_stat.points);
                    }
                }
            }
            prfmsg(FRANKB);
            outprf(usrnum);
            clrprf();
            prf("");
        } else {
            prfmsg(NORANK);
        }
    }
    btupmt(usrnum, PROMPT);
}

/* Age outstanding challenges and check games for inactive players. */
void idle_tick()
{
    int i;
    int j;
    int save;

    setmbk(catalog);
    setbtv(stat_file);
    for (i = 0; i < nterms; i++) {
        if (players[i].timer != 0) {
            players[i].timer -= TICKTIM;
        }
    }
    for (i = 0; i < nterms; i++) {
        if (players[i].game != -1 && games[players[i].game].turn == i && players[i].mode == MD_PLAY) {
            btupmt(i, 0);
            if (players[i].idle > 5) {
                players[i].idle = 0;
                players[players[i].opp].idle = 0;
                games[players[i].game].turn = -1;
                USR(i)->substt = ST_MENU;
                if (onsys(stats[i].userid)) {
                    save = usrnum;
                    curusr(othusn);
                    prfmlt(SKIPYOU, &stats[i]);
                    prfmlt(FOURSHRT);
                    btupmt(i, PROMPT);
                    injoth();
                    curusr(save);
                }
                USR(players[i].opp)->substt = ST_MENU;
                if (onsys(stats[players[i].opp].userid)) {
                    save = usrnum;
                    curusr(othusn);
                    prfmlt(YOURGAIN, &stats[players[i].opp], &stats[i]);
                    prfmlt(FOURSHRT);
                    btupmt(players[i].opp, PROMPT);
                    injoth();
                    curusr(save);
                }
                for (j = 0; j < nterms; j++) {
                    if (games[players[i].game].chal != j && games[players[i].game].oppo != j
                        && our_state() == USR(j)->state && USR(j)->substt == ST_PLAY
                        && players[i].game == players[j].game && players[j].mode == MD_WATCH) {
                        btupmt(j, 0);
                        USR(j)->substt = ST_MENU;
                        players[j].mode = MD_MENU;
                        if (onsys(uacoff(j)->userid)) {
                            save = usrnum;
                            curusr(othusn);
                            prfmlt(FOURFEIT, &stats[players[i].opp], &stats[i],
                                   uacoff(i)->sex == 'M' ? "his" : "her");
                            prfmlt(FOURSHRT);
                            btupmt(j, PROMPT);
                            injoth();
                            curusr(save);
                        }
                    }
                }
                clrprf();
                forfeit(i);
                players[players[i].opp].game = -1;
                players[i].game = -1;
                players[players[i].opp].chall = -1;
                players[i].chall = -1;
                players[players[i].opp].opp = -1;
                players[i].opp = -1;
            } else if (players[i].idle == 5) {
                if (onsys(stats[i].userid)) {
                    save = usrnum;
                    curusr(othusn);
                    prfmlt(FINWARN, &stats[i], TICKTIM);
                    players[i].idle++;
                    curusr(save);
                }
            } else if (players[i].idle > 1) {
                if (onsys(stats[i].userid)) {
                    save = usrnum;
                    curusr(othusn);
                    prfmlt(MOVENOW, &stats[i]);
                    players[i].idle++;
                    curusr(save);
                }
            } else {
                btupmt(i, PROMPT);
                players[i].idle++;
            }
            if (players[i].idle > 2) {
                if (uacoff(i)->ansifl & ANSON) {
                    ansi_board(players[i].game, i);
                } else {
                    text_board(players[i].game, i);
                }
                btupmt(i, PROMPT);
                outmlt(i);
                clrprf();
            }
        }
    }
    rtkick(TICKTIM, idle_tick);
}

/* Return a random integer from 1 through the supplied limit. */
int random_to(int limit)
{
    return(rand() % limit + 1);
}

/* Mark the winning four tiles for display on the final board. */
void mark_row()
{
    int num;
    int row;
    int col;
    int tile;
    int dir;
    int i;

    setmbk(catalog);
    setbtv(stat_file);
    num = me->game;
    row = games[num].row;
    col = games[num].col;
    if (games[num].chal == usrnum) {
        tile = TL_CHAL;
    } else {
        tile = TL_OPPO;
    }
    dir = DR_FALLING;
    for (i = 1; i < 4 && games[num].board[row - i][col - i] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row - i][col - i] = tile * WONMULT;
        }
    }
    dir = DR_ACROSS;
    for (i = 1; i < 4 && games[num].board[row][col - i] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row][col - i] = tile * WONMULT;
        }
    }
    dir = DR_RISING;
    for (i = 1; i < 4 && games[num].board[row + i][col - i] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row + i][col - i] = tile * WONMULT;
        }
    }
    dir = DR_DOWN;
    for (i = 1; i < 4 && games[num].board[row + i][col] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row + i][col] = tile * WONMULT;
        }
    }
    dir = DR_FALLING;
    for (i = 1; i < 4 && games[num].board[row + i][col + i] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row + i][col + i] = tile * WONMULT;
        }
    }
    dir = DR_ACROSS;
    for (i = 1; i < 4 && games[num].board[row][col + i] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row][col + i] = tile * WONMULT;
        }
    }
    dir = DR_RISING;
    for (i = 1; i < 4 && games[num].board[row - i][col + i] == tile; i++) {
        if (games[num].dir == dir) {
            games[num].board[row - i][col + i] = tile * WONMULT;
        }
    }
    games[num].board[row][col] = tile * WONMULT;
}

/* Display the current player's record and rank. */
void show_stats()
{
    setmbk(catalog);
    set_rank(usrnum);
    name_rank(usrnum);
    prfmsg(YOURSTAT, me->rank, mystat, mystat->wins, mystat->losses, mystat->ties,
           mystat->wins + mystat->losses + mystat->ties, mystat->points);
}

/* Tell the caller whose move is due. */
void whose_turn()
{
    char mark[2];

    setmbk(catalog);
    if (me->mode == MD_PLAY) {
        if (games[me->game].chal == usrnum) {
            strcpy(mark, "X");
        } else {
            strcpy(mark, "O");
        }
        if (games[me->game].turn == usrnum) {
            prfmsg(PLSMOVE, mystat, mark);
        } else {
            prfmsg(PLSHOLD, &stats[me->opp]);
        }
    } else {
        prfmsg(WHOSTURN, me->game + 1, &stats[games[me->game].turn]);
    }
}

/* Parse a private message and resolve its recipients. */
void whisper()
{
    int found; /* Result of the partial user-name lookup. */

    setmbk(catalog);
    if (!hasmkey(WHPFOUR)) {
        prfmsg(FNOWSP);
        whose_turn();
        return;
    }
    if (!onsys(margv[0] + 1)) {
        if ((found = find_names()) == 1) {
            return;
        }
        if (found == -2) {
            prf("***\rPlease be more specific with the User-ID.\r");
        } else {
            prf("***\rCan't locate that User-ID please try again.\r");
        }
        return;
    }
    if (our_state() != othusp->state) {
        prfmsg(NOTFOUR, margv[0] + 1);
    } else {
        prf("");
        send_whisper();
    }
}

/* Deliver the private message to the selected channels. */
void send_whisper()
{
    int i;

    setmbk(catalog);
    prf("***\rWhispered from (%s): ", usaptr);
    for (i = 1; i < margc; i++) {
        prf(margv[i]);
        prf(" ");
    }
    prf("\r");
    outprf(othusn);
    if (show_whispers == 1) {
        prfmsg(FOURWHSP);
        btupmt(usrnum, PROMPT);
    }
}

/* Return the host state number assigned to FOURmation. */
int our_state()
{
    return(our_number);
}

/* Resolve user names supplied as message recipients. */
int find_names()
{
    static char name[60];
    int i;
    int j;
    int count;
    int usn;

    count = 0;
    strcpy(name, margv[0] + 1);
    strcat(name, " ");
    if (margc > 1) {
        for (i = 1; i < margc; i++) {
            if (i > 1) {
                strcat(name, " ");
            }
            strcat(name, margv[i]);
            for (j = 0; j < nterms; j++) {
                if (our_state() == USR(j)->state) {
                    if (sameto(name, uacoff(j)->userid)) {
                        count++;
                        usn = j;
                    } else if (strlen(name) > NAMSIZ) {
                        return(-2);
                    }
                }
            }
            if (count == 1) {
                for (j = i + 1; j < margc; j++) {
                    strcat(name, " ");
                    strcat(name, margv[j]);
                    if (!sameto(name, uacoff(usn)->userid)) {
                        break;
                    }
                }
                whisper_to(usn, j);
                return(1);
            }
        }
    }
    return(-1);
}

/* Send the current whisper to one recipient. */
void whisper_to(int usn, int first)
{
    int i;

    prf("***\rWhispered from (%s): ", usaptr);
    for (i = first; i < margc; i++) {
        if (i > first) {
            prf(" ");
        }
        prf(margv[i]);
    }
    prf("\r");
    outprf(usn);
    if (show_whispers == 1) {
        prfmsg(FOURWHSP);
        btupmt(usrnum, PROMPT);
    }
}

/* Set or clear the invitation bit for one channel in another's record. */
void set_invite(int usn, int chan, int on)
{
    int word;
    int bit;

    if (!on) {
        word = chan / 16;
        bit = 1 << (chan % 16);
        players[usn].invite[word] &= ~bit;
    } else {
        word = chan / 16;
        bit = 1 << (chan % 16);
        players[usn].invite[word] |= bit;
    }
}

/* Set or clear an invitation bit on the supplied player record. */
void mark_invite(struct player *plr, int chan, int on)
{
    int word;
    int bit;

    if (!on) {
        word = chan / 16;
        bit = 1 << (chan % 16);
        plr->invite[word] &= ~bit;
    } else {
        word = chan / 16;
        bit = 1 << (chan % 16);
        plr->invite[word] |= bit;
    }
}

#include "license.h"
