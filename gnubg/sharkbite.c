/*
 * sharkbite.c -- "Shark Bite" special dice mode
 *
 * See sharkbite.h and docs/special_dice_design.txt.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "config.h"
#include "backgammon.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "sharkbite.h"
#include "reroll.h"
#include "botpersona.h"
#include "positionid.h"

int fSharkBite = FALSE;
unsigned int nSharkBiteRank = 0;

typedef struct {
    int nPlies;                 /* [ranking] ply: evaluation depth for the 21 rolls */
    int fCubeful;               /* [ranking] cubeful */
    int fCheckCubeful;          /* [mistake_check] cubeful: mistake measurement */
    int fFullPly;               /* [ranking] full_ply: best move of each roll found at ply too */
    int aanPool[3][2];          /* [pools]: first and last rank (1 = best roll) for
                                 * minor mistake, mistake, blunder */
    int fLog;                   /* [debug] log */
} sbsettings;

static sbsettings sb = { 0, TRUE, TRUE, FALSE, {{1, 9}, {1, 6}, {1, 3}}, FALSE };
static char *szIni = NULL;      /* path of the ini file that was looked at */
static gint64 mtimeIni = -2;    /* modification time of the loaded ini file (-1 = none) */

/* "5-6" or "3" -> first, last rank. Returns FALSE when it is not valid. */
static int
ParseRange(const char *sz, int anRange[2])
{
    int lo, hi;
    char ch;

    if (!g_ascii_strcasecmp(sz, "none") || !g_ascii_strcasecmp(sz, "off") || !g_strcmp0(sz, "0")) {
        anRange[0] = anRange[1] = 0;    /* no special roll for this level */
        return TRUE;
    }

    if (sscanf(sz, " %d - %d %c", &lo, &hi, &ch) == 2 || (sscanf(sz, " %d %c", &lo, &ch) == 1 && (hi = lo, TRUE))) {
        if (lo < 1 || hi > 21 || lo > hi)
            return FALSE;
        anRange[0] = lo;
        anRange[1] = hi;
        return TRUE;
    }
    return FALSE;
}

static int
IniBool(GKeyFile * pkf, const char *szGroup, const char *szKey, int fDefault)
{
    char *sz = g_key_file_get_string(pkf, szGroup, szKey, NULL);
    int f = fDefault;

    if (sz) {
        g_strstrip(sz);
        if (!g_ascii_strcasecmp(sz, "yes") || !g_ascii_strcasecmp(sz, "true") || !g_ascii_strcasecmp(sz, "on")
            || !g_ascii_strcasecmp(sz, "1"))
            f = TRUE;
        else if (!g_ascii_strcasecmp(sz, "no") || !g_ascii_strcasecmp(sz, "false") || !g_ascii_strcasecmp(sz, "off")
                 || !g_ascii_strcasecmp(sz, "0"))
            f = FALSE;
        g_free(sz);
    }
    return f;
}

/* The ini file: $GNUBG_SHARKBITE, else shark_bite.ini in the folder that holds the bots folder. */
static char *
IniPath(void)
{
    const char *szEnv = g_getenv("GNUBG_SHARKBITE");
    char *szBots, *szParent, *szPath;

    if (szEnv && *szEnv)
        return g_strdup(szEnv);

    szBots = BotPersonaFolder();
    szParent = g_path_get_dirname(szBots);
    szPath = g_build_filename(szParent, "shark_bite.ini", NULL);
    g_free(szParent);
    g_free(szBots);
    return szPath;
}

/* (Re)read the ini file when it is new or has changed. Missing file or keys = defaults. */
static void
LoadSettings(void)
{
    char *szPath = IniPath();
    GStatBuf st;
    gint64 mtime = -1;
    GKeyFile *pkf;
    char *szData = NULL;
    gsize cb = 0;
    static const char *const aszKey[3] = { "minor_mistake", "mistake", "blunder" };
    int i;

    if (g_stat(szPath, &st) == 0)
        mtime = (gint64) st.st_mtime;

    if (szIni && !strcmp(szIni, szPath) && mtime == mtimeIni) {
        g_free(szPath);
        return;
    }

    g_free(szIni);
    szIni = szPath;
    mtimeIni = mtime;

    /* defaults */
    sb.nPlies = 2;              /* same as the shipped shark_bite.ini: rank the 21 rolls at 2-ply */
    sb.fCubeful = TRUE;
    sb.fCheckCubeful = TRUE;
    sb.fFullPly = FALSE;
    sb.aanPool[0][0] = 0;       /* minor mistake: ordinary roll (2-ply is too noisy at this size) */
    sb.aanPool[0][1] = 0;
    sb.aanPool[1][0] = 1;
    sb.aanPool[1][1] = 6;
    sb.aanPool[2][0] = 1;
    sb.aanPool[2][1] = 3;
    sb.fLog = FALSE;

    if (mtime < 0 || !g_file_get_contents(szIni, &szData, &cb, NULL))
        return;

    pkf = g_key_file_new();
    {
        const char *pch = szData;

        if (cb >= 3 && (guchar) pch[0] == 0xEF && (guchar) pch[1] == 0xBB && (guchar) pch[2] == 0xBF) {
            pch += 3;
            cb -= 3;
        }
        if (!g_key_file_load_from_data(pkf, pch, cb, G_KEY_FILE_NONE, NULL)) {
            g_key_file_free(pkf);
            g_free(szData);
            outputf("Shark Bite: could not read %s, using defaults.\n", szIni);
            return;
        }
    }
    g_free(szData);

    {
        GError *pge = NULL;
        int n = g_key_file_get_integer(pkf, "ranking", "ply", &pge);

        if (pge)
            g_clear_error(&pge);
        else if (n >= 0 && n <= 4)
            sb.nPlies = n;
    }
    sb.fCubeful = IniBool(pkf, "ranking", "cubeful", TRUE);
    sb.fFullPly = IniBool(pkf, "ranking", "full_ply", FALSE);
    sb.fCheckCubeful = IniBool(pkf, "mistake_check", "cubeful", TRUE);
    sb.fLog = IniBool(pkf, "debug", "log", FALSE);

    for (i = 0; i < 3; i++) {
        char *sz = g_key_file_get_string(pkf, "pools", aszKey[i], NULL);

        if (sz) {
            int an[2];

            if (ParseRange(g_strstrip(sz), an)) {
                sb.aanPool[i][0] = an[0];
                sb.aanPool[i][1] = an[1];
            } else
                outputf("Shark Bite: bad range `%s' for %s in %s (use e.g. 5-6), keeping the default.\n",
                        sz, aszKey[i], szIni);
            g_free(sz);
        }
    }
    g_key_file_free(pkf);
}

static void
Log(const char *szFmt, ...) G_GNUC_PRINTF(1, 2);

static void
Log(const char *szFmt, ...)
{
    va_list ap;
    char *szMsg, *szDir, *szLog;
    FILE *pf;

    if (!sb.fLog)
        return;

    va_start(ap, szFmt);
    szMsg = g_strdup_vprintf(szFmt, ap);
    va_end(ap);

    szDir = g_path_get_dirname(szIni);
    szLog = g_build_filename(szDir, "shark_bite.log", NULL);
    pf = g_fopen(szLog, "a");
    if (pf) {
        fputs(szMsg, pf);
        fclose(pf);
    }
    g_free(szLog);
    g_free(szDir);
    g_free(szMsg);
}

/* Uniform integer 0..n-1 from the dice generator (two dice = 36 equal outcomes, rejection sampling). */
static int
RandomBelow(int n, rng * prng, rngcontext * rngctx, int *prc)
{
    const int nLimit = 36 - 36 % n;
    unsigned int an[2];
    int v;

    do {
        if (RollDice(an, prng, rngctx) < 0) {
            *prc = -1;
            return 0;
        }
        v = (int) (an[0] - 1) * 6 + (int) (an[1] - 1);
    } while (v >= nLimit);

    return v % n;
}

/*
 * How bad was the last checker play of the opponent of the player on roll?
 * Returns SKILL_NONE (no mistake / nothing to look at) or SKILL_DOUBTFUL, SKILL_BAD, SKILL_VERYBAD
 * (note: SKILL_VERYBAD is 0 and SKILL_NONE is 3).
 * The loss is evaluated at 2 plies with the normal move filter, whatever
 * the user's analysis settings are. Cube decisions are ignored: the last
 * MOVE_NORMAL record of the current game is used.
 */
static int
MoverSkill(int fRoller, float *prLoss)
{
    listOLD *pl;
    moverecord *pmr = NULL;
    matchstate msT;
    int fFound = FALSE;
    TanBoard anBoardMove;
    cubeinfo ci;
    movelist ml;
    positionkey key;
    evalcontext ec;
    float rLoss = 0.0f;
    unsigned int k;

    *prLoss = 0.0f;

    if (!plGame || !plLastMove)
        return SKILL_NONE;

    for (pl = plLastMove; pl && pl != plGame; pl = pl->plPrev) {
        moverecord *p = (moverecord *) pl->p;

        if (!p || p->mt == MOVE_GAMEINFO)
            break;
        if (p->mt == MOVE_NORMAL) {
            pmr = p;
            break;
        }
    }

    if (!pmr || pmr->fPlayer == fRoller || pmr->n.anMove[0] < 0 || !pmr->anDice[0])
        return SKILL_NONE;

    /* replay the game up to that move to get the position before it */
    memset(&msT, 0, sizeof msT);
    for (pl = plGame->plNext; pl != plGame; pl = pl->plNext) {
        moverecord *q = (moverecord *) pl->p;

        FixMatchState(&msT, q);
        if ((q->mt == MOVE_NORMAL || q->mt == MOVE_DOUBLE) && q->fPlayer != msT.fMove) {
            SwapSides(msT.anBoard);
            msT.fMove = q->fPlayer;
        }
        if (q == pmr) {
            fFound = TRUE;
            break;
        }
        ApplyMoveRecord(&msT, plGame, q);
    }
    if (!fFound)
        return SKILL_NONE;

    GetMatchStateCubeInfo(&ci, &msT);

    memcpy(anBoardMove, msT.anBoard, sizeof anBoardMove);
    ApplyMove(anBoardMove, pmr->n.anMove, FALSE);
    PositionKey((ConstTanBoard) anBoardMove, &key);

    ec = aecSettings[SETTINGS_2PLY];
    ec.fCubeful = sb.fCheckCubeful;
    ec.fDeterministic = TRUE;
    ec.rNoise = 0.0f;

    ml.cMoves = 0;
    ml.amMoves = NULL;
    if (FindnSaveBestMoves(&ml, (int) pmr->anDice[0], (int) pmr->anDice[1], (ConstTanBoard) msT.anBoard, &key, TRUE,
                           arSkillLevel[SKILL_DOUBTFUL], &ci, &ec, defaultFilters) < 0) {
        g_free(ml.amMoves);
        return SKILL_NONE;
    }

    for (k = 0; k < ml.cMoves; k++)
        if (EqualKeys(key, ml.amMoves[k].key)) {
            rLoss = ml.amMoves[0].rScore - ml.amMoves[k].rScore;
            break;
        }
    g_free(ml.amMoves);

    *prLoss = rLoss;

    return Skill(-rLoss);       /* SKILL_NONE (=3) when there is no mistake */
}

/* index into aecSettings for 0..4 plies (the SETTINGS_nPLY values are not consecutive) */
static int
PlySetting(int nPlies)
{
    static const int an[5] = { SETTINGS_0PLY, SETTINGS_1PLY, SETTINGS_2PLY, SETTINGS_3PLY, SETTINGS_4PLY };

    return an[nPlies < 0 ? 0 : nPlies > 4 ? 4 : nPlies];
}

typedef struct {
    float r;
    int nIndex;
    unsigned int anDice[2];
} rollscore;

/* best roll for the roller first; ties keep the generation order */
static int
CompareRollScore(const void *p1, const void *p2)
{
    const rollscore *a = (const rollscore *) p1;
    const rollscore *b = (const rollscore *) p2;

    if (a->r > b->r)
        return -1;
    if (a->r < b->r)
        return +1;
    return a->nIndex - b->nIndex;
}

/* Score all 21 distinct rolls for the player on roll and sort them, best first. */
static void
RankRolls(rollscore ars[21], const TanBoard anBoard, const cubeinfo * pci)
{
    evalcontext ec = aecSettings[PlySetting(sb.nPlies)];
    int i, j, k;

    ec.fCubeful = sb.fCubeful;
    ec.fDeterministic = TRUE;
    ec.rNoise = 0.0f;

    for (i = 1, k = 0; i <= 6; i++)
        for (j = 1; j <= i; j++, k++) {
            float r = 0.0f;
            int fDone = FALSE;

            if (sb.fFullPly && sb.nPlies > 0) {
                /* best move of every roll found at the same depth */
                movelist ml;
                positionkey key;

                memset(&key, 0, sizeof key);
                ml.cMoves = 0;
                ml.amMoves = NULL;
                if (FindnSaveBestMoves(&ml, i, j, anBoard, &key, TRUE, 0.0f, pci, &ec, defaultFilters) >= 0 &&
                    ml.cMoves > 0) {
                    r = ml.amMoves[0].rScore;
                    fDone = TRUE;
                }
                g_free(ml.amMoves);
            }
            if (!fDone) {
                /* best move at 0 plies, resulting position evaluated at nPlies */
                float ar[NUM_ROLLOUT_OUTPUTS];

                EvaluateRoll(ar, i, j, anBoard, pci, &ec);
                r = ec.fCubeful ? ar[OUTPUT_CUBEFUL_EQUITY] : ar[OUTPUT_EQUITY];
                r = pci->nMatchTo ? 1.0f - r : -r;
            }
            ars[k].r = r;
            ars[k].nIndex = k;
            ars[k].anDice[0] = (unsigned int) i;
            ars[k].anDice[1] = (unsigned int) j;
        }
    qsort(ars, 21, sizeof(rollscore), CompareRollScore);
}

extern int
SharkBiteRoll(unsigned int anDice[2], rng * prng, rngcontext * rngctx, TanBoard anBoard)
{
    int rc = 0;
    float rLoss;
    int skill, iPool, lo, hi, n, iPick;
    cubeinfo ci;
    rollscore ars[21];
    gdouble dTime;
    GTimer *ptm;
    static const char *const aszLevel[3] = { "minor mistake", "mistake", "blunder" };

    LoadSettings();

    nSharkBiteRank = 0;
    skill = MoverSkill(ms.fTurn, &rLoss);

    if (skill == SKILL_NONE) {
        rc = RollDice(anDice, prng, rngctx);
        Log("loss %.3f  level none  roll %u-%u\n", rLoss, anDice[0], anDice[1]);
        return rc;
    }

    iPool = (skill == SKILL_VERYBAD) ? 2 : (skill == SKILL_BAD) ? 1 : 0;
    lo = sb.aanPool[iPool][0];
    hi = sb.aanPool[iPool][1];
    if (hi < 1) {               /* no special roll for this level */
        rc = RollDice(anDice, prng, rngctx);
        Log("loss %.3f  level %s  pool none  roll %u-%u\n", rLoss, aszLevel[iPool], anDice[0], anDice[1]);
        return rc;
    }

    /* rank all 21 distinct rolls for the player on roll */
    GetMatchStateCubeInfo(&ci, &ms);
    ptm = g_timer_new();
    RankRolls(ars, (ConstTanBoard) anBoard, &ci);
    dTime = g_timer_elapsed(ptm, NULL);
    g_timer_destroy(ptm);

    n = hi - lo + 1;
    iPick = lo - 1 + RandomBelow(n, prng, rngctx, &rc);
    if (rc < 0)
        return rc;

    anDice[0] = ars[iPick].anDice[0];
    anDice[1] = ars[iPick].anDice[1];
    /* the order of the two dice is random, as with ordinary rolls */
    if (anDice[0] != anDice[1] && RandomBelow(2, prng, rngctx, &rc) == 1) {
        unsigned int t = anDice[0];

        anDice[0] = anDice[1];
        anDice[1] = t;
    }
    if (rc < 0)
        return rc;

    nSharkBiteRank = (unsigned int) (iPick + 1);
    Log("loss %.3f  level %s  pool %d-%d  roll %u-%u (rank %d)  ranking %.0f ms\n", rLoss, aszLevel[iPool], lo, hi,
        anDice[0], anDice[1], iPick + 1, dTime * 1000.0);
    return 0;
}

/*
 * Diagnostic: "show sharkbite verify". Walks the current game and, for every
 * checker play that follows another checker play, prints the loss of the
 * previous mover's play, the level, the pool it should have used, and the rank
 * of the roll that was actually thrown among the 21 rolls (as ranked now with
 * the ini settings).
 */
extern void
SharkBiteVerify(void)
{
    listOLD *pl, *plSave = plLastMove;
    matchstate msT;
    int nMoves = 0, nTrig = 0, nOk = 0;
    static const char *const aszLevel[4] = { "blunder", "mistake", "minor", "none" };

    if (!plGame) {
        outputl("No game.");
        return;
    }
    LoadSettings();
    memset(&msT, 0, sizeof msT);
    outputf("ranking: %d-ply cubeful=%d\n", sb.nPlies, sb.fCubeful);
    for (pl = plGame->plNext; pl != plGame; pl = pl->plNext) {
        moverecord *q = (moverecord *) pl->p;

        FixMatchState(&msT, q);
        if ((q->mt == MOVE_NORMAL || q->mt == MOVE_DOUBLE) && q->fPlayer != msT.fMove) {
            SwapSides(msT.anBoard);
            msT.fMove = q->fPlayer;
        }
        if (q->mt == MOVE_NORMAL && q->anDice[0]) {
            float rLoss;
            int skill;
            rollscore ars[21];
            cubeinfo ci;
            int k, rank = 0, iPool, lo, hi, fOk;

            nMoves++;
            plLastMove = pl->plPrev;
            skill = MoverSkill(q->fPlayer, &rLoss);
            plLastMove = plSave;

            if (skill == SKILL_NONE || sb.aanPool[(skill == SKILL_VERYBAD) ? 2 : (skill == SKILL_BAD) ? 1 : 0][1] < 1) {
                outputf("move %3d  player %d  roll %u-%u  prev loss %.3f  level none  (ordinary roll)\n",
                        nMoves, q->fPlayer, q->anDice[0], q->anDice[1], rLoss);
            } else {
                iPool = (skill == SKILL_VERYBAD) ? 2 : (skill == SKILL_BAD) ? 1 : 0;
                lo = sb.aanPool[iPool][0];
                hi = sb.aanPool[iPool][1];
                GetMatchStateCubeInfo(&ci, &msT);
                RankRolls(ars, (ConstTanBoard) msT.anBoard, &ci);
                for (k = 0; k < 21; k++)
                    if ((ars[k].anDice[0] == q->anDice[0] && ars[k].anDice[1] == q->anDice[1]) ||
                        (ars[k].anDice[0] == q->anDice[1] && ars[k].anDice[1] == q->anDice[0]))
                        rank = k + 1;
                fOk = (rank >= lo && rank <= hi);
                nTrig++;
                nOk += fOk;
                outputf("move %3d  player %d  roll %u-%u  prev loss %.3f  level %s  pool %d-%d  rank %2d  %s\n",
                        nMoves, q->fPlayer, q->anDice[0], q->anDice[1], rLoss, aszLevel[skill], lo, hi, rank,
                        fOk ? "OK" : "OUTSIDE POOL");
            }
        }
        ApplyMoveRecord(&msT, plGame, q);
    }
    outputf("rolls %d, triggered %d, inside pool %d\n", nMoves, nTrig, nOk);
}

extern void
SharkBiteEnable(int fEnable)
{
    if (fEnable) {
        if (rngCurrent != RNG_ISAAC) {
            char sz[1] = "";

            SetRNG(&rngCurrent, rngctxCurrent, RNG_ISAAC, sz);
        }
        fCheat = FALSE;
        RerollFinishPending();
        fReroll = FALSE;        /* Shark Bite and Re-roll are exclusive */
        fSharkBite = TRUE;
        LoadSettings();
        outputl(_("Shark Bite is enabled."));
    } else {
        fSharkBite = FALSE;
        outputl(_("Shark Bite is disabled."));
    }
}
