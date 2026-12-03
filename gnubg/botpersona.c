/*
 * botpersona.c -- bot personality ("profile") support
 *
 * See botpersona.h for the overview.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "config.h"
#include "backgammon.h"

#include <glib.h>
#include <string.h>

#include "botpersona.h"
#include "rollout.h"
#include "positionid.h"

/* Equity differences smaller than this are treated as ties. */
#define TIE_EPSILON 1.0e-6f

/* A gammon price at or below this means "gammons are worthless now"
 * (for example 1-point match, or 6-6 in a 7-point match). */
#define GAMMON_PRICE_EPSILON 0.001f

typedef enum {
    CRIT_EQUITY,
    CRIT_WIN,
    CRIT_GAMMON_WIN,
    CRIT_BG_WIN,
    CRIT_GAMMON_LOSS,
    CRIT_BG_LOSS
} critid;

typedef struct {
    critid id;
    int fMax;                   /* TRUE: higher is better, FALSE: lower is better */
} criterion;

typedef enum {
    MODE_CRITERION,             /* best by primary / secondary criterion */
    MODE_NTH_BEST,              /* the n-th best allowed move */
    MODE_RANDOM_TOP_N,          /* random among the n best allowed moves */
    MODE_ROLLOUT,               /* roll out the best candidates, play the best rollout result */
    MODE_SHOT_TIERS             /* moves with no shot, else no direct shot, else all; then primary criterion */
} selmode;

struct _botpersona {
    char *szFile;               /* file name without folder / extension */
    char *szName;
    char *szTitle;
    double rSortPr;             /* sort_pr, or -1 when not set */
    char *szDescription;

    /* [analysis] */
    int nPlies;
    int iMoveFilter;

    /* [checker_play] */
    float rMaxLoss;             /* < 0: no limit */
    selmode mode;
    int nRank;                  /* MODE_NTH_BEST */
    int fFewerLast;             /* MODE_NTH_BEST: fewer than nRank allowed -> play the last allowed (else the best) */
    int nTopN;                  /* MODE_RANDOM_TOP_N */
    int nRolloutTrials;         /* MODE_ROLLOUT: number of trials per candidate */
    int nRolloutCandidates;     /* MODE_ROLLOUT: how many of the best moves are rolled out */
    criterion primary;
    int fHasSecondary;
    criterion secondary;
    float rTolerance;           /* values this close count as "the same" */
    int fBestIfGammonIrrelevant;
    int fBestInRace;
    int fDebug;
    float rPunishThreshold;     /* punish_opponent_error: < 0 = rule off */

    /* counters of the punish rule (debug output) */
    unsigned int nPunishMoves;  /* checker decisions with at least two moves */
    unsigned int nPunishFired;  /* the opponent's last checker move was a mistake of at least the threshold */
    unsigned int nPunishChanged;        /* fired AND the best move differs from what the bot would have played */

    /* [analysis] cube_ply: -1 = not set (the player's own cube setting is used) */
    int nCubePlies;

    /* [cube] */
    float rCubeNoise;           /* noise added to the cube evaluation (0 = none) */
    float rMaxCubeLoss;         /* < 0: no limit */
    int iDoublePref;            /* PREF_BEST, PREF_DOUBLE or PREF_NODOUBLE */
    int iTakePref;              /* PREF_BEST, PREF_TAKE or PREF_PASS */
    int fBestCubeInRace;
};

/* cube preferences */
#define PREF_BEST     0
#define PREF_DOUBLE   1         /* double_preference = double */
#define PREF_NODOUBLE 2         /* double_preference = no_double */
#define PREF_TAKE     1         /* take_preference = take */
#define PREF_PASS     2         /* take_preference = pass */

static const struct {
    const char *szName;
    critid id;
    int fMaxByDefault;
} acrit[] = {
    {"equity", CRIT_EQUITY, TRUE},
    {"win", CRIT_WIN, TRUE},
    {"gammon_win", CRIT_GAMMON_WIN, TRUE},
    {"bg_win", CRIT_BG_WIN, TRUE},
    {"gammon_loss", CRIT_GAMMON_LOSS, FALSE},
    {"bg_loss", CRIT_BG_LOSS, FALSE},
    {NULL, CRIT_EQUITY, TRUE}
};

/* "max:gammon_win", "min:gammon_loss" or just "gammon_win" */
static int
ParseCriterion(const char *sz, criterion * pc)
{
    const char *pch = sz;
    int fMax = -1;
    int i;

    if (!g_ascii_strncasecmp(pch, "max:", 4)) {
        fMax = TRUE;
        pch += 4;
    } else if (!g_ascii_strncasecmp(pch, "min:", 4)) {
        fMax = FALSE;
        pch += 4;
    }

    for (i = 0; acrit[i].szName; ++i)
        if (!g_ascii_strcasecmp(pch, acrit[i].szName)) {
            pc->id = acrit[i].id;
            pc->fMax = (fMax == -1) ? acrit[i].fMaxByDefault : fMax;
            return 0;
        }

    return -1;
}

static float
CriterionValue(const criterion * pc, const move * pm)
{
    switch (pc->id) {
    case CRIT_EQUITY:
        return pm->rScore;
    case CRIT_WIN:
        return pm->arEvalMove[OUTPUT_WIN];
    case CRIT_GAMMON_WIN:
        return pm->arEvalMove[OUTPUT_WINGAMMON];
    case CRIT_BG_WIN:
        return pm->arEvalMove[OUTPUT_WINBACKGAMMON];
    case CRIT_GAMMON_LOSS:
        return pm->arEvalMove[OUTPUT_LOSEGAMMON];
    case CRIT_BG_LOSS:
        return pm->arEvalMove[OUTPUT_LOSEBACKGAMMON];
    }
    return pm->rScore;
}

/* Is this criterion about gammons / backgammons? If yes, *pfRelevant tells
 * whether a gammon is worth anything right now for the side the criterion
 * is about (the player on roll for "win" criteria, the opponent for "loss"
 * criteria). */
static int
CriterionIsGammonRelated(critid id, const cubeinfo * pci, int *pfRelevant)
{
    float rPrice;

    switch (id) {
    case CRIT_GAMMON_WIN:
        rPrice = pci->arGammonPrice[pci->fMove];
        break;
    case CRIT_BG_WIN:
        rPrice = pci->arGammonPrice[2 + pci->fMove];
        break;
    case CRIT_GAMMON_LOSS:
        rPrice = pci->arGammonPrice[!pci->fMove];
        break;
    case CRIT_BG_LOSS:
        rPrice = pci->arGammonPrice[2 + !pci->fMove];
        break;
    default:
        return FALSE;
    }

    *pfRelevant = (rPrice > GAMMON_PRICE_EPSILON);
    return TRUE;
}

/* The folder with the personality files. The first existing folder of:
 *   $GNUBG_BOTS, $GNUBG_BOTLAR (older name),
 *   <program folder>\bots and <program folder>\..\bots  (Windows; the program
 *   folder is the one that holds the "bin" folder gnubg.exe is in),
 *   ./bots.
 * If none exists, "bots" is returned. Free with g_free. */
extern char *
BotPersonaFolder(void)
{
    GPtrArray *pa = g_ptr_array_new_with_free_func(g_free);
    const char *sz;
    char *szResult = NULL;
    guint i;

    sz = g_getenv("GNUBG_BOTS");
    if (sz && *sz)
        g_ptr_array_add(pa, g_strdup(sz));
    sz = g_getenv("GNUBG_BOTLAR");
    if (sz && *sz)
        g_ptr_array_add(pa, g_strdup(sz));
#if defined(G_OS_WIN32)
    {
        gchar *szPrefix = g_win32_get_package_installation_directory_of_module(NULL);

        if (szPrefix) {
            g_ptr_array_add(pa, g_build_filename(szPrefix, "bots", NULL));
            g_ptr_array_add(pa, g_build_filename(szPrefix, "..", "bots", NULL));
            g_free(szPrefix);
        }
    }
#endif
    g_ptr_array_add(pa, g_strdup("bots"));

    for (i = 0; i < pa->len && !szResult; ++i)
        if (g_file_test((const char *) g_ptr_array_index(pa, i), G_FILE_TEST_IS_DIR))
            szResult = g_strdup((const char *) g_ptr_array_index(pa, i));

    g_ptr_array_free(pa, TRUE);
    return szResult ? szResult : g_strdup("bots");
}

static char *
FilePath(const char *szName)
{
    char *szDir = BotPersonaFolder();
    char *szFile, *szPath;

    szFile = g_strdup_printf("%s.ini", szName);
    szPath = g_build_filename(szDir, szFile, NULL);
    g_free(szFile);
    g_free(szDir);
    return szPath;
}

static char *
GetStringOr(GKeyFile * pkf, const char *szGroup, const char *szKey, const char *szDefault)
{
    char *sz = g_key_file_get_string(pkf, szGroup, szKey, NULL);

    return sz ? g_strstrip(sz) : g_strdup(szDefault);
}

/* Older personality files used Turkish group and key names. Copy any such
 * value to the English name (unless the English name is also present), so
 * both spellings keep working. */
static void
MigrateOldNames(GKeyFile * pkf)
{
    static const char *const aszMap[][4] = {
        {"kimlik", "isim", "identity", "name"},
        {"kimlik", "unvan", "identity", "title"},
        {"kimlik", "aciklama", "identity", "description"},
        {"analiz", "ply", "analysis", "ply"},
        {"analiz", "hamle_filtresi", "analysis", "move_filter"},
        {"checker_secimi", "maksimum_equity_kaybi", "checker_play", "max_equity_loss"},
        {"checker_secimi", "birincil_olcut", "checker_play", "primary_criterion"},
        {"checker_secimi", "ikincil_olcut", "checker_play", "secondary_criterion"},
        {"checker_secimi", "gammon_anlamsizsa_en_iyi_hamle", "checker_play", "best_move_if_gammon_irrelevant"},
        {"checker_secimi", "hata_ayiklama", "checker_play", "debug"}
    };
    size_t i;

    for (i = 0; i < G_N_ELEMENTS(aszMap); ++i)
        if (g_key_file_has_key(pkf, aszMap[i][0], aszMap[i][1], NULL) &&
            !g_key_file_has_key(pkf, aszMap[i][2], aszMap[i][3], NULL)) {
            char *szValue = g_key_file_get_value(pkf, aszMap[i][0], aszMap[i][1], NULL);

            if (szValue) {
                g_key_file_set_value(pkf, aszMap[i][2], aszMap[i][3], szValue);
                g_free(szValue);
            }
        }
}

/* yes/no value: yes/no, true/false, 1/0 (also the older evet/hayir, acik/kapali) */
static int
GetBool(GKeyFile * pkf, const char *szGroup, const char *szKey, int fDefault)
{
    char *sz = g_key_file_get_string(pkf, szGroup, szKey, NULL);
    int f = fDefault;

    if (sz) {
        g_strstrip(sz);
        if (!g_ascii_strcasecmp(sz, "evet") || !g_ascii_strcasecmp(sz, "true") ||
            !g_ascii_strcasecmp(sz, "yes") || !g_ascii_strcasecmp(sz, "1") || !g_ascii_strcasecmp(sz, "acik"))
            f = TRUE;
        else if (!g_ascii_strcasecmp(sz, "hayir") || !g_ascii_strcasecmp(sz, "false") ||
                 !g_ascii_strcasecmp(sz, "no") || !g_ascii_strcasecmp(sz, "0") || !g_ascii_strcasecmp(sz, "kapali"))
            f = FALSE;
        g_free(sz);
    }
    return f;
}

/* integer key with a default (also when the key is missing) */
static int
GetIntOr(GKeyFile * pkf, const char *szGroup, const char *szKey, int nDefault)
{
    GError *pge = NULL;
    int n = g_key_file_get_integer(pkf, szGroup, szKey, &pge);

    if (pge) {
        g_clear_error(&pge);
        return nDefault;
    }
    return n;
}

/* floating point key with a default (also when the key is missing) */
static double
GetDoubleOr(GKeyFile * pkf, const char *szGroup, const char *szKey, double rDefault)
{
    GError *pge = NULL;
    double r = g_key_file_get_double(pkf, szGroup, szKey, &pge);

    if (pge) {
        g_clear_error(&pge);
        return rDefault;
    }
    return r;
}

extern botpersona *
BotPersonaLoad(const char *szName, char **pszError)
{
    GKeyFile *pkf;
    GError *pge = NULL;
    botpersona *pbp;
    char *szPath, *sz;
    const char *pch;

    if (pszError)
        *pszError = NULL;

    /* only simple names: no folders, no dots */
    if (!szName || !*szName) {
        if (pszError)
            *pszError = g_strdup("No personality name given.");
        return NULL;
    }
    for (pch = szName; *pch; ++pch)
        if (!g_ascii_isalnum(*pch) && *pch != '_' && *pch != '-') {
            if (pszError)
                *pszError = g_strdup_printf("`%s' is not a valid personality name "
                                            "(use only letters, digits, `_' and `-').", szName);
            return NULL;
        }

    szPath = FilePath(szName);
    pkf = g_key_file_new();

    /* Read the file ourselves so that files saved by Notepad work: skip a
     * UTF-8 byte order mark, and accept old Turkish ANSI (Windows-1254)
     * files by converting them. */
    {
        char *szData = NULL;
        gsize cbData = 0;
        const char *pchData;
        char *szConv = NULL;
        int fOk;

        if (!g_file_get_contents(szPath, &szData, &cbData, &pge)) {
            if (pszError)
                *pszError = g_strdup_printf("Could not read `%s': %s", szPath, pge->message);
            g_error_free(pge);
            g_key_file_free(pkf);
            g_free(szPath);
            return NULL;
        }

        pchData = szData;
        if (cbData >= 3 && (guchar) pchData[0] == 0xEF && (guchar) pchData[1] == 0xBB && (guchar) pchData[2] == 0xBF) {
            pchData += 3;
            cbData -= 3;
        }

        if (!g_utf8_validate(pchData, (gssize) cbData, NULL)) {
            szConv = g_convert(pchData, (gssize) cbData, "UTF-8", "CP1254", NULL, &cbData, NULL);
            if (szConv)
                pchData = szConv;
        }

        fOk = g_key_file_load_from_data(pkf, pchData, cbData, G_KEY_FILE_NONE, &pge);
        g_free(szConv);
        g_free(szData);

        if (!fOk) {
            if (pszError)
                *pszError = g_strdup_printf("Could not read `%s': %s", szPath, pge->message);
            g_error_free(pge);
            g_key_file_free(pkf);
            g_free(szPath);
            return NULL;
        }
    }

    pbp = g_new0(botpersona, 1);
    pbp->szFile = g_strdup(szName);

    MigrateOldNames(pkf);

    pbp->szName = GetStringOr(pkf, "identity", "name", szName);
    pbp->szTitle = GetStringOr(pkf, "identity", "title", "");
    pbp->szDescription = GetStringOr(pkf, "identity", "description", "");
    {
        GError *pgeSort = NULL;

        /* [identity] sort_pr: only used to order the bot list (strongest = lowest PR first) */
        pbp->rSortPr = g_key_file_get_double(pkf, "identity", "sort_pr", &pgeSort);
        if (pgeSort) {
            g_clear_error(&pgeSort);
            pbp->rSortPr = -1.0;
        }
    }

    /* [analysis]: defaults are 2-ply and the "large" move filter */
    pbp->nPlies = GetIntOr(pkf, "analysis", "ply", 2);
    if (pbp->nPlies < 0 || pbp->nPlies > 4) {
        if (pszError)
            *pszError = g_strdup_printf("%s: [analysis] ply must be between 0 and 4.", szPath);
        goto fail;
    }

    sz = GetStringOr(pkf, "analysis", "move_filter", "large");
    if (!g_ascii_strcasecmp(sz, "normal"))
        pbp->iMoveFilter = 0;
    else if (!g_ascii_strcasecmp(sz, "large"))
        pbp->iMoveFilter = 1;
    else {
        if (pszError)
            *pszError = g_strdup_printf("%s: [analysis] move_filter must be `normal' or `large' (not `%s').",
                                        szPath, sz);
        g_free(sz);
        goto fail;
    }
    g_free(sz);

    /* [checker_play] */
    pbp->rMaxLoss = (float) g_key_file_get_double(pkf, "checker_play", "max_equity_loss", &pge);
    if (pge) {
        g_clear_error(&pge);
        pbp->rMaxLoss = -1.0f;
    } else if (pbp->rMaxLoss < 0.0f) {
        if (pszError)
            *pszError = g_strdup_printf("%s: max_equity_loss cannot be negative.", szPath);
        goto fail;
    }

    sz = GetStringOr(pkf, "checker_play", "selection_mode", "criterion");
    if (!g_ascii_strcasecmp(sz, "criterion"))
        pbp->mode = MODE_CRITERION;
    else if (!g_ascii_strcasecmp(sz, "nth_best"))
        pbp->mode = MODE_NTH_BEST;
    else if (!g_ascii_strcasecmp(sz, "random_top_n"))
        pbp->mode = MODE_RANDOM_TOP_N;
    else if (!g_ascii_strcasecmp(sz, "rollout"))
        pbp->mode = MODE_ROLLOUT;
    else if (!g_ascii_strcasecmp(sz, "shot_tiers"))
        pbp->mode = MODE_SHOT_TIERS;
    else {
        if (pszError)
            *pszError = g_strdup_printf("%s: selection_mode must be `criterion', `nth_best', "
                                        "`random_top_n', `rollout' or `shot_tiers' (not `%s').", szPath, sz);
        g_free(sz);
        goto fail;
    }
    g_free(sz);

    pbp->nRolloutTrials = GetIntOr(pkf, "checker_play", "rollout_trials", 36);
    pbp->nRolloutCandidates = GetIntOr(pkf, "checker_play", "rollout_candidates", 3);
    if (pbp->nRolloutTrials < 1 || pbp->nRolloutTrials > 1000000 ||
        pbp->nRolloutCandidates < 1 || pbp->nRolloutCandidates > 20) {
        if (pszError)
            *pszError = g_strdup_printf("%s: rollout_trials must be 1-1000000 and rollout_candidates 1-20.", szPath);
        goto fail;
    }

    pbp->nRank = GetIntOr(pkf, "checker_play", "rank", 2);
    pbp->nTopN = GetIntOr(pkf, "checker_play", "top_n", 3);
    sz = GetStringOr(pkf, "checker_play", "if_fewer_moves", "best");
    if (!g_ascii_strcasecmp(sz, "last"))
        pbp->fFewerLast = TRUE;
    else if (!g_ascii_strcasecmp(sz, "best"))
        pbp->fFewerLast = FALSE;
    else {
        if (pszError)
            *pszError = g_strdup_printf("%s: if_fewer_moves must be `best' or `last'.", szPath);
        g_free(sz);
        goto fail;
    }
    g_free(sz);
    if (pbp->nRank < 1 || pbp->nTopN < 1) {
        if (pszError)
            *pszError = g_strdup_printf("%s: rank and top_n must be at least 1.", szPath);
        goto fail;
    }

    sz = GetStringOr(pkf, "checker_play", "primary_criterion", "max:equity");
    if (ParseCriterion(sz, &pbp->primary)) {
        if (pszError)
            *pszError = g_strdup_printf("%s: unknown primary_criterion `%s' (equity, win, gammon_win, "
                                        "bg_win, gammon_loss, bg_loss; optionally with max: or min:).", szPath, sz);
        g_free(sz);
        goto fail;
    }
    g_free(sz);

    sz = GetStringOr(pkf, "checker_play", "secondary_criterion", "");
    if (*sz) {
        if (ParseCriterion(sz, &pbp->secondary)) {
            if (pszError)
                *pszError = g_strdup_printf("%s: unknown secondary_criterion `%s'.", szPath, sz);
            g_free(sz);
            goto fail;
        }
        pbp->fHasSecondary = TRUE;
    }
    g_free(sz);

    pbp->rTolerance = (float) g_key_file_get_double(pkf, "checker_play", "criterion_tolerance", &pge);
    if (pge) {
        g_clear_error(&pge);
        pbp->rTolerance = 0.001f;
    } else if (pbp->rTolerance < 0.0f) {
        if (pszError)
            *pszError = g_strdup_printf("%s: criterion_tolerance cannot be negative.", szPath);
        goto fail;
    }

    pbp->fBestIfGammonIrrelevant = GetBool(pkf, "checker_play", "best_move_if_gammon_irrelevant", FALSE);
    pbp->fBestInRace = GetBool(pkf, "checker_play", "best_move_in_race", FALSE);
    pbp->fDebug = GetBool(pkf, "checker_play", "debug", FALSE);

    /* punish_opponent_error (optional): when the opponent's previous checker move lost at least
     * this much equity (his best move minus the move he played, evaluated with this bot's own
     * ply and filter), the bot plays its best move on this one move. Not set = rule off. */
    pbp->rPunishThreshold = (float) GetDoubleOr(pkf, "checker_play", "punish_opponent_error", -1.0);
    if (pbp->rPunishThreshold < 0.0f)
        pbp->rPunishThreshold = -1.0f;

    /* cube ply (optional) */
    pbp->nCubePlies = GetIntOr(pkf, "analysis", "cube_ply", -1);
    if (pbp->nCubePlies < -1 || pbp->nCubePlies > 4) {
        if (pszError)
            *pszError = g_strdup_printf("%s: [analysis] cube_ply must be between 0 and 4.", szPath);
        goto fail;
    }

    /* [cube] cube_noise (optional): standard deviation of the noise added to this
     * bot's cube evaluation (0 = none). Makes the cube play weaker, like its checker play. */
    pbp->rCubeNoise = (float) GetDoubleOr(pkf, "cube", "cube_noise", 0.0);
    if (pbp->rCubeNoise < 0.0f || pbp->rCubeNoise > 1.0f) {
        if (pszError)
            *pszError = g_strdup_printf("%s: [cube] cube_noise must be between 0 and 1.", szPath);
        goto fail;
    }

    /* [cube] */
    pbp->rMaxCubeLoss =(float) g_key_file_get_double(pkf, "cube", "max_cube_loss", &pge);
    if (pge) {
        g_clear_error(&pge);
        pbp->rMaxCubeLoss = -1.0f;
    } else if (pbp->rMaxCubeLoss < 0.0f) {
        if (pszError)
            *pszError = g_strdup_printf("%s: max_cube_loss cannot be negative.", szPath);
        goto fail;
    }

    sz = GetStringOr(pkf, "cube", "double_preference", "best");
    if (!g_ascii_strcasecmp(sz, "best"))
        pbp->iDoublePref = PREF_BEST;
    else if (!g_ascii_strcasecmp(sz, "double"))
        pbp->iDoublePref = PREF_DOUBLE;
    else if (!g_ascii_strcasecmp(sz, "no_double"))
        pbp->iDoublePref = PREF_NODOUBLE;
    else {
        if (pszError)
            *pszError = g_strdup_printf("%s: [cube] double_preference must be `double', `no_double' or "
                                        "`best' (not `%s').", szPath, sz);
        g_free(sz);
        goto fail;
    }
    g_free(sz);

    sz = GetStringOr(pkf, "cube", "take_preference", "best");
    if (!g_ascii_strcasecmp(sz, "best"))
        pbp->iTakePref = PREF_BEST;
    else if (!g_ascii_strcasecmp(sz, "take"))
        pbp->iTakePref = PREF_TAKE;
    else if (!g_ascii_strcasecmp(sz, "pass"))
        pbp->iTakePref = PREF_PASS;
    else {
        if (pszError)
            *pszError = g_strdup_printf("%s: [cube] take_preference must be `take', `pass' or "
                                        "`best' (not `%s').", szPath, sz);
        g_free(sz);
        goto fail;
    }
    g_free(sz);

    pbp->fBestCubeInRace = GetBool(pkf, "cube", "best_cube_in_race", FALSE);

    g_key_file_free(pkf);
    g_free(szPath);
    return pbp;

  fail:
    BotPersonaFree(pbp);
    g_key_file_free(pkf);
    g_free(szPath);
    return NULL;
}

static gint
CompareListEntries(gconstpointer a, gconstpointer b)
{
    const botlistentry *pa = (const botlistentry *) a, *pb = (const botlistentry *) b;
    int fa = pa->rSortPr >= 0.0, fb = pb->rSortPr >= 0.0;

    /* bots with sort_pr first, lowest PR (strongest) to highest; the rest by file name */
    if (fa != fb)
        return fb - fa;
    if (fa && pa->rSortPr != pb->rSortPr)
        return pa->rSortPr < pb->rSortPr ? -1 : 1;
    return g_ascii_strcasecmp(pa->szFile, pb->szFile);
}

/* All personality files of the bots folder (strongest bot first, i.e. lowest sort_pr first, then by file name). A file
 * that cannot be loaded is listed too, with szError set. */
extern GList *
BotPersonaList(void)
{
    GList *list = NULL;
    char *szDir = BotPersonaFolder();
    GDir *pd = g_dir_open(szDir, 0, NULL);
    const char *szEntry;

    if (pd) {
        while ((szEntry = g_dir_read_name(pd)) != NULL) {
            botlistentry *pe;
            botpersona *pbp;
            char *szError = NULL, *szBase;

            if (!g_str_has_suffix(szEntry, ".ini"))
                continue;

            szBase = g_strndup(szEntry, strlen(szEntry) - 4);
            pe = g_new0(botlistentry, 1);
            pe->szFile = szBase;

            pbp = BotPersonaLoad(szBase, &szError);
            if (pbp) {
                pe->szName = g_strdup(BotPersonaDisplayName(pbp));
                pe->szTitle = g_strdup(BotPersonaTitle(pbp));
                pe->szDescription = g_strdup(BotPersonaDescription(pbp));
                pe->rSortPr = pbp->rSortPr;
                BotPersonaFree(pbp);
            } else {
                pe->szName = g_strdup(szBase);
                pe->szTitle = g_strdup("");
                pe->rSortPr = -1.0;
                pe->szDescription = g_strdup("");
                pe->szError = szError ? szError : g_strdup("The file could not be loaded.");
            }
            list = g_list_prepend(list, pe);
        }
        g_dir_close(pd);
    }

    g_free(szDir);
    return g_list_sort(list, CompareListEntries);
}

extern void
BotPersonaListFree(GList * list)
{
    GList *pl;

    for (pl = list; pl; pl = g_list_next(pl)) {
        botlistentry *pe = (botlistentry *) pl->data;

        g_free(pe->szFile);
        g_free(pe->szName);
        g_free(pe->szTitle);
        g_free(pe->szDescription);
        g_free(pe->szError);
        g_free(pe);
    }
    g_list_free(list);
}

extern void
BotPersonaFree(botpersona * pbp)
{
    if (!pbp)
        return;

    g_free(pbp->szFile);
    g_free(pbp->szName);
    g_free(pbp->szTitle);
    g_free(pbp->szDescription);
    g_free(pbp);
}

extern const char *
BotPersonaFileName(const botpersona * pbp)
{
    return pbp->szFile;
}

extern const char *
BotPersonaDisplayName(const botpersona * pbp)
{
    return pbp->szName;
}

extern const char *
BotPersonaTitle(const botpersona * pbp)
{
    return pbp->szTitle;
}

extern const char *
BotPersonaDescription(const botpersona * pbp)
{
    return pbp->szDescription;
}

extern void
BotPersonaGetEval(const botpersona * pbp, evalcontext * pec, movefilter aamf[MAX_FILTER_PLIES][MAX_FILTER_PLIES])
{
    /* the predefined 0-ply .. 4-ply settings (the adaptive levels sit between 2 and 3 ply) */
    *pec = aecSettings[pbp->nPlies <= 2 ? SETTINGS_0PLY + pbp->nPlies : pbp->nPlies == 3 ? SETTINGS_3PLY : SETTINGS_4PLY];
    memcpy(aamf, aaamfMoveFilterSettings[pbp->iMoveFilter],
           sizeof(movefilter) * MAX_FILTER_PLIES * MAX_FILTER_PLIES);
}

extern int
BotPersonaCubePly(const botpersona * pbp)
{
    return pbp->nCubePlies;
}

extern float
BotPersonaCubeNoise(const botpersona * pbp)
{
    return pbp ? pbp->rCubeNoise : 0.0f;
}

extern float
BotPersonaPunishThreshold(const botpersona * pbp)
{
    return pbp ? pbp->rPunishThreshold : -1.0f;
}

extern void
BotPersonaPunishLog(const botpersona * pbp, float rError, int fFire)
{
    if (pbp->fDebug)
        outputf("[%s] punish: opponent's last checker move lost %.4f (threshold %.4f) -> %s\n",
                pbp->szName, rError, pbp->rPunishThreshold, fFire ? "FIRE" : "no");
}

extern int
BotPersonaHasCubeRules(const botpersona * pbp)
{
    return pbp->iDoublePref != PREF_BEST || pbp->iTakePref != PREF_BEST;
}

/* "Race": no contact left (race and bearoff positions) */
static int
IsRace(ConstTanBoard anBoard, bgvariation bgv)
{
    const positionclass pc = ClassifyPosition(anBoard, bgv);

    return (pc >= CLASS_BEAROFF2 && pc <= CLASS_RACE);
}

extern int
BotPersonaCubeRulesApply(const botpersona * pbp, ConstTanBoard anBoard, bgvariation bgv)
{
    if (!BotPersonaHasCubeRules(pbp))
        return FALSE;
    if (pbp->fBestCubeInRace && anBoard && IsRace(anBoard, bgv))
        return FALSE;
    return TRUE;
}

/*
 * Cube equities (arDouble, from FindCubeDecision, in units of the current
 * cube, from the point of view of the player who may double):
 *   ND  = no double,  D/T = double and opponent takes,  D/P = double and
 *   opponent passes. Doubling is worth min(D/T, D/P) (the opponent chooses).
 *
 * "Loss" of an action = how much worse it is than the best action.
 */
extern int
BotPersonaWantsDouble(const botpersona * pbp, const float arDouble[4], int fRedouble)
{
    const float rND = arDouble[OUTPUT_NODOUBLE];
    const float rDouble = MIN(arDouble[OUTPUT_TAKE], arDouble[OUTPUT_DROP]);
    const int fBestIsDouble = (rDouble >= rND);
    const float rLossDouble = MAX(0.0f, rND - rDouble);
    const float rLossNoDouble = MAX(0.0f, rDouble - rND);
    const float rCap = pbp->rMaxCubeLoss;
    int fDouble;
    const char *szWhy;

    switch (pbp->iDoublePref) {
    case PREF_DOUBLE:
        /* double whenever doubling loses no more than the limit */
        fDouble = fBestIsDouble || rCap < 0.0f || rLossDouble <= rCap + TIE_EPSILON;
        szWhy = "prefers to double";
        break;
    case PREF_NODOUBLE:
        /* do not double unless not doubling loses more than the limit */
        fDouble = fBestIsDouble && rCap >= 0.0f && rLossNoDouble > rCap + TIE_EPSILON;
        szWhy = "prefers not to double";
        break;
    default:
        fDouble = fBestIsDouble;
        szWhy = "best action";
        break;
    }

    if (pbp->fDebug) {
        char szCap[32] = "none";

        if (rCap >= 0.0f)
            g_snprintf(szCap, sizeof(szCap), "%.4f", rCap);
        outputf("[%s] cube: %s? ND %+.4f  D/T %+.4f  D/P %+.4f | doubling loses %.4f, not doubling loses %.4f | "
                "limit %s | %s -> %s\n",
                pbp->szName, fRedouble ? "redouble" : "double", rND, arDouble[OUTPUT_TAKE], arDouble[OUTPUT_DROP],
                rLossDouble, rLossNoDouble, szCap, szWhy, fDouble ? "DOUBLE" : "no double");
    }

    return fDouble;
}

extern int
BotPersonaWantsTake(const botpersona * pbp, const float arDouble[4])
{
    /* Seen from the player who is doubled: taking is worse than passing
     * by (D/T - D/P) when D/T > D/P, and passing is worse than taking by
     * (D/P - D/T) when D/P > D/T. */
    const float rLossTake = MAX(0.0f, arDouble[OUTPUT_TAKE] - arDouble[OUTPUT_DROP]);
    const float rLossPass = MAX(0.0f, arDouble[OUTPUT_DROP] - arDouble[OUTPUT_TAKE]);
    const int fBestIsTake = (arDouble[OUTPUT_TAKE] <= arDouble[OUTPUT_DROP]);
    const float rCap = pbp->rMaxCubeLoss;
    int fTake;
    const char *szWhy;

    switch (pbp->iTakePref) {
    case PREF_TAKE:
        fTake = fBestIsTake || rCap < 0.0f || rLossTake <= rCap + TIE_EPSILON;
        szWhy = "prefers to take";
        break;
    case PREF_PASS:
        fTake = !(!fBestIsTake || rCap < 0.0f || rLossPass <= rCap + TIE_EPSILON);
        szWhy = "prefers to pass";
        break;
    default:
        fTake = fBestIsTake;
        szWhy = "best action";
        break;
    }

    if (pbp->fDebug) {
        char szCap[32] = "none";

        if (rCap >= 0.0f)
            g_snprintf(szCap, sizeof(szCap), "%.4f", rCap);
        outputf("[%s] cube: take? D/T %+.4f  D/P %+.4f | taking loses %.4f, passing loses %.4f | limit %s | %s -> %s\n",
                pbp->szName, arDouble[OUTPUT_TAKE], arDouble[OUTPUT_DROP], rLossTake, rLossPass, szCap, szWhy,
                fTake ? "TAKE" : "PASS");
    }

    return fTake;
}

/* Keep only the entries of ai[0..*pn) whose criterion value is the best one
 * or within the tolerance of the best one. */
static void
KeepBestByCriterion(const botpersona * pbp, const criterion * pc, const movelist * pml, int *ai, unsigned int *pn)
{
    unsigned int i, nKept = 0;
    float rBest = CriterionValue(pc, &pml->amMoves[ai[0]]);

    for (i = 1; i < *pn; ++i) {
        const float r = CriterionValue(pc, &pml->amMoves[ai[i]]);

        if (pc->fMax ? r > rBest : r < rBest)
            rBest = r;
    }

    for (i = 0; i < *pn; ++i) {
        const float r = CriterionValue(pc, &pml->amMoves[ai[i]]);
        const float rDiff = pc->fMax ? rBest - r : r - rBest;

        if (rDiff <= pbp->rTolerance + TIE_EPSILON)
            ai[nKept++] = ai[i];
    }

    *pn = nKept;
}

/* Rollout progress is not shown for a bot: this function does nothing. */
static void
NoRolloutProgress(float UNUSED(arOutput[][NUM_ROLLOUT_OUTPUTS]), float UNUSED(arStdDev[][NUM_ROLLOUT_OUTPUTS]),
                  const rolloutcontext * UNUSED(prc), const cubeinfo UNUSED(aci[]),
                  unsigned int UNUSED(initial_game_count), const int UNUSED(iGame), const int UNUSED(iAlternative),
                  const int UNUSED(nRank), const float UNUSED(rJsd), const int UNUSED(fStopped),
                  const int UNUSED(fShowRanks), int UNUSED(fCubeRollout), void *UNUSED(pUserData))
{
}

/* GNU Backgammon's default rollout settings, with the number of trials given
 * by the personality: cubeful, variance reduction and quasi-random dice,
 * checker play 0-ply and cube decisions 2-ply inside the rollout, played to
 * the end of the game (no truncation). The user's own rollout settings are
 * replaced only while the bot rolls out (the caller restores them). */
static void
SetupRolloutContext(rolloutcontext * prc, unsigned int nTrials)
{
    static const evalcontext ecChequer = { .fCubeful = TRUE, .nPlies = 0, .fUsePrune = FALSE, .fDeterministic = TRUE, .rNoise = 0.0f };
    static const evalcontext ecCube = { .fCubeful = TRUE, .nPlies = 2, .fUsePrune = TRUE, .fDeterministic = TRUE, .rNoise = 0.0f };
    int i;

    for (i = 0; i < 2; ++i) {
        prc->aecChequer[i] = ecChequer;
        prc->aecChequerLate[i] = ecChequer;
        prc->aecCube[i] = ecCube;
        prc->aecCubeLate[i] = ecCube;
        memcpy(prc->aaamfChequer[i], aaamfMoveFilterSettings[0], sizeof(prc->aaamfChequer[i]));
        memcpy(prc->aaamfLate[i], aaamfMoveFilterSettings[0], sizeof(prc->aaamfLate[i]));
    }
    prc->aecChequerTrunc = ecCube;
    prc->aecCubeTrunc = ecCube;

    prc->fCubeful = TRUE;
    prc->fVarRedn = TRUE;
    prc->fInitial = FALSE;
    prc->fRotate = TRUE;
    prc->fLateEvals = FALSE;
    prc->fDoTruncate = FALSE;
    prc->fStopOnSTD = FALSE;
    prc->fStopOnJsd = FALSE;
    prc->fStopMoveOnJsd = FALSE;
    prc->nTrials = nTrials;
}

/* Rolls out the best candidates (aiAllowed is sorted best 2-ply equity first)
 * and returns the index (into pml->amMoves) of the one with the best rollout
 * equity, or -1 if the rollout failed. *pszReport receives a text for the debug
 * output. The rollout runs on COPIES of the moves, so the stored move list
 * keeps its plain 2-ply evaluations (the PR analysis must not see rollout noise). */
static int
RolloutBest(const botpersona * pbp, const movelist * pml, const cubeinfo * pci, const int *aiAllowed,
            unsigned int nAllowed, char **pszReport)
{
    const unsigned int nCand = MIN(nAllowed, (unsigned int) pbp->nRolloutCandidates);
    move *am = g_new(move, nCand);
    move **ppm = g_new(move *, nCand);
    cubeinfo *aci = g_new(cubeinfo, nCand);
    cubeinfo **ppci = g_new(cubeinfo *, nCand);
    rolloutcontext rcSave;
    const int fSaveProgress = fShowProgress;
    const gint64 t0 = g_get_monotonic_time();
    unsigned int k;
    int res, iBest = -1;
    GString *gs = g_string_new("");

    for (k = 0; k < nCand; ++k) {
        am[k] = pml->amMoves[aiAllowed[k]];
        ppm[k] = &am[k];
        aci[k] = *pci;
        ppci[k] = &aci[k];
    }

    memcpy(&rcSave, &rcRollout, sizeof(rcRollout));
    SetupRolloutContext(&rcRollout, (unsigned int) pbp->nRolloutTrials);
    fShowProgress = FALSE;
    outputoff();
    res = ScoreMoveRollout(ppm, ppci, (int) nCand, NoRolloutProgress, NULL);
    outputon();
    fShowProgress = fSaveProgress;
    memcpy(&rcRollout, &rcSave, sizeof(rcRollout));

    if (res >= 0) {
        float rBest = 0.0f;

        for (k = 0; k < nCand; ++k)
            if (iBest < 0 || am[k].rScore > rBest) {
                iBest = aiAllowed[k];
                rBest = am[k].rScore;
            }

        g_string_append_printf(gs, "  rollout of %u move(s), %d trials each, %.1f s:\n", nCand, pbp->nRolloutTrials,
                               (double) (g_get_monotonic_time() - t0) / 1.0e6);
        for (k = 0; k < nCand; ++k)
            g_string_append_printf(gs, "  %c #%-2d 2-ply %+.4f  rollout %+.4f (+/- %.4f)  win %5.1f%%  gammon %5.1f%%\n",
                                   aiAllowed[k] == iBest ? '*' : ' ', aiAllowed[k], pml->amMoves[aiAllowed[k]].rScore,
                                   am[k].rScore, am[k].arEvalStdDev[OUTPUT_CUBEFUL_EQUITY],
                                   100.0f * am[k].arEvalMove[OUTPUT_WIN], 100.0f * am[k].arEvalMove[OUTPUT_WINGAMMON]);
    } else {
        g_string_append(gs, "  rollout failed or was interrupted\n");
    }

    *pszReport = g_string_free(gs, FALSE);
    g_free(ppci);
    g_free(aci);
    g_free(ppm);
    g_free(am);
    return iBest;
}

/*
 * Shots left by a candidate move (see docs/bot_cautious_spec.txt).
 *
 * anAfter is the position after the move (player who moved = index 1). All 21
 * distinct opponent rolls are enumerated with the move generator. A roll is a
 * "shot" when some legal opponent move hits (a checker of ours ends on the
 * bar; with a checker on the bar the opponent must enter first, which the
 * generator takes care of). It is a "direct shot" when such a hit is made
 * with ONE die: the hitting step starts on a point that holds an opponent
 * checker in the position before the roll. *pnShots / *pnDirect receive the
 * number of the 36 rolls (0-36).
 */
static void
CountShots(ConstTanBoard anAfter, int *pnShots, int *pnDirect)
{
    TanBoard an;
    int d0, d1;

    *pnShots = *pnDirect = 0;

    memcpy(an, anAfter, sizeof(TanBoard));
    SwapSides(an);              /* now index 1 = opponent (on roll), index 0 = us */

    for (d0 = 1; d0 <= 6; ++d0)
        for (d1 = 1; d1 <= d0; ++d1) {
            movelist ml;
            unsigned int i;
            int fHit = FALSE, fDirect = FALSE;
            const int nWeight = (d0 == d1) ? 1 : 2;

            GenerateMoves(&ml, (ConstTanBoard) an, d0, d1, FALSE);

            for (i = 0; i < ml.cMoves && !fDirect; ++i) {
                const int *anMove = ml.amMoves[i].anMove;
                TanBoard anResult;
                int k;

                memcpy(anResult, an, sizeof(TanBoard));
                ApplyMove(anResult, anMove, FALSE);
                if (anResult[0][24] <= an[0][24])
                    continue;   /* no hit */

                fHit = TRUE;
                for (k = 0; k < 8 && anMove[k] >= 0; k += 2) {
                    const int iFrom = anMove[k], iTo = anMove[k + 1];

                    if (iTo >= 0 && iTo <= 23 && an[0][23 - iTo] == 1 && an[1][iFrom] > 0)
                        fDirect = TRUE;
                }
            }

            if (fHit)
                *pnShots += nWeight;
            if (fDirect)
                *pnDirect += nWeight;
        }
}

extern int
BotPersonaChooseMove(botpersona * pbp, const movelist * pml, const cubeinfo * pci,
                     ConstTanBoard anBoard, int fPunish)
{
    int fPunished = FALSE, fPunishChanged = FALSE;

    const unsigned int n = pml->cMoves;
    unsigned int i, j, nMaxPly = 0;
    int iBest = -1, iChosen;
    float rBestScore = 0.0f;
    int *aiCand, *aiAllowed;
    unsigned int nCand = 0, nAllowed = 0;
    const char *szWhy = "";
    char *szRolloutReport = NULL;
    int fRace = FALSE;
    int *anShots = NULL, *anDirect = NULL, *aiTier = NULL;      /* MODE_SHOT_TIERS only */

    if (n < 2)
        return 0;

    /* Only moves evaluated at the full ply can be compared fairly; moves
     * that were pruned by the move filter were scored at a lower ply. */
    for (i = 0; i < n; ++i)
        if (pml->amMoves[i].esMove.ec.nPlies > nMaxPly)
            nMaxPly = pml->amMoves[i].esMove.ec.nPlies;

    aiCand = g_new(int, n);
    aiAllowed = g_new(int, n);

    for (i = 0; i < n; ++i)
        if (pml->amMoves[i].esMove.ec.nPlies == nMaxPly) {
            aiCand[nCand++] = (int) i;
            if (iBest < 0 || pml->amMoves[i].rScore > rBestScore) {
                iBest = (int) i;
                rBestScore = pml->amMoves[i].rScore;
            }
        }

    iChosen = iBest;

    /* "Race": no contact left (race and bearoff positions) */
    if (anBoard) {
        const positionclass pc = ClassifyPosition(anBoard, pci->bgv);

        fRace = (pc >= CLASS_BEAROFF2 && pc <= CLASS_RACE);
    }

    /* allowed = candidates within the loss limit, best equity first */
    for (i = 0; i < nCand; ++i) {
        const move *pm = &pml->amMoves[aiCand[i]];

        if (pbp->rMaxLoss >= 0.0f && rBestScore - pm->rScore > pbp->rMaxLoss + TIE_EPSILON)
            continue;
        aiAllowed[nAllowed++] = aiCand[i];
    }
    for (i = 1; i < nAllowed; ++i) {    /* stable insertion sort by equity, descending */
        const int iMove = aiAllowed[i];

        for (j = i; j > 0 && pml->amMoves[aiAllowed[j - 1]].rScore < pml->amMoves[iMove].rScore; --j)
            aiAllowed[j] = aiAllowed[j - 1];
        aiAllowed[j] = iMove;
    }

    if (pbp->mode == MODE_SHOT_TIERS && !(pbp->fBestInRace && fRace)) {
        anShots = g_new0(int, n);
        anDirect = g_new0(int, n);
        aiTier = g_new(int, n);
        for (i = 0; i < nCand; ++i) {
            TanBoard anAfter;

            PositionFromKey(anAfter, &pml->amMoves[aiCand[i]].key);
            CountShots((ConstTanBoard) anAfter, &anShots[aiCand[i]], &anDirect[aiCand[i]]);
        }
    }

    if (pbp->fBestInRace && fRace) {
        szWhy = "race: best equity";
    } else {
        int fGammonRelated, fRelevant = TRUE;

        fGammonRelated = CriterionIsGammonRelated(pbp->primary.id, pci, &fRelevant);

        if (pbp->mode == MODE_CRITERION && pbp->fBestIfGammonIrrelevant && fGammonRelated && !fRelevant) {
            szWhy = "gammons are worthless now: best equity";
        } else if (nAllowed) {
            switch (pbp->mode) {
            case MODE_CRITERION:
                {
                    unsigned int nLeft = nAllowed;
                    criterion critEquity = { CRIT_EQUITY, TRUE };

                    KeepBestByCriterion(pbp, &pbp->primary, pml, aiAllowed, &nLeft);
                    if (pbp->fHasSecondary && nLeft > 1)
                        KeepBestByCriterion(pbp, &pbp->secondary, pml, aiAllowed, &nLeft);
                    if (nLeft > 1) {    /* still tied: best equity (the list is sorted) */
                        KeepBestByCriterion(pbp, &critEquity, pml, aiAllowed, &nLeft);
                        szWhy = "criterion (ties: best equity)";
                    } else {
                        szWhy = "criterion";
                    }
                    iChosen = aiAllowed[0];
                }
                break;

            case MODE_SHOT_TIERS:
                {
                    unsigned int nLeft = 0;
                    int nTier = 3;
                    criterion critEquity = { CRIT_EQUITY, TRUE };

                    /* tier 1: moves leaving no shot; tier 2: no direct shot; tier 3: all moves */
                    for (i = 0; i < nAllowed; ++i)
                        if (anShots[aiAllowed[i]] == 0)
                            aiTier[nLeft++] = aiAllowed[i];
                    nTier = 1;
                    if (!nLeft) {
                        nTier = 2;
                        for (i = 0; i < nAllowed; ++i)
                            if (anDirect[aiAllowed[i]] == 0)
                                aiTier[nLeft++] = aiAllowed[i];
                    }
                    if (!nLeft) {
                        nTier = 3;
                        for (i = 0; i < nAllowed; ++i)
                            aiTier[nLeft++] = aiAllowed[i];
                    }
                    memcpy(aiAllowed, aiTier, nLeft * sizeof(int));     /* keeps the best-equity-first order */

                    KeepBestByCriterion(pbp, &pbp->primary, pml, aiAllowed, &nLeft);
                    if (pbp->fHasSecondary && nLeft > 1)
                        KeepBestByCriterion(pbp, &pbp->secondary, pml, aiAllowed, &nLeft);
                    if (nLeft > 1)
                        KeepBestByCriterion(pbp, &critEquity, pml, aiAllowed, &nLeft);
                    iChosen = aiAllowed[0];
                    szWhy = nTier == 1 ? "shot tier 1: no shot left" :
                        nTier == 2 ? "shot tier 2: no direct shot left" : "shot tier 3: every move leaves a direct shot";
                }
                break;

            case MODE_NTH_BEST:
                if (nAllowed >= (unsigned int) pbp->nRank) {
                    iChosen = aiAllowed[pbp->nRank - 1];
                    szWhy = "n-th best allowed move";
                } else if (pbp->fFewerLast && nAllowed > 0) {
                    iChosen = aiAllowed[nAllowed - 1];
                    szWhy = "fewer than n allowed moves: last allowed move";
                } else {
                    iChosen = aiAllowed[0];
                    szWhy = "fewer than n allowed moves: best equity";
                }
                break;

            case MODE_RANDOM_TOP_N:
                {
                    const unsigned int nPool = MIN(nAllowed, (unsigned int) pbp->nTopN);

                    iChosen = aiAllowed[g_random_int_range(0, (gint32) nPool)];
                    szWhy = "random among the top n allowed moves";
                }
                break;

            case MODE_ROLLOUT:
                if (nAllowed < 2) {
                    iChosen = aiAllowed[0];
                    szWhy = "only one move: no rollout";
                } else {
                    const int iRollout = RolloutBest(pbp, pml, pci, aiAllowed, nAllowed, &szRolloutReport);

                    if (iRollout >= 0) {
                        iChosen = iRollout;
                        szWhy = "best rollout result";
                    } else {
                        iChosen = aiAllowed[0];
                        szWhy = "rollout failed: best 2-ply move";
                    }
                }
                break;
            }
        }
    }

    /* the opponent's last checker move was a clear mistake: play the best move (not in race, where
     * the best move is played anyway) */
    pbp->nPunishMoves++;
    if (fPunish) {
        pbp->nPunishFired++;
        if (!(pbp->fBestInRace && fRace)) {
            fPunished = TRUE;
            fPunishChanged = (iChosen != iBest);
            iChosen = iBest;
            szWhy = "punish: opponent's mistake -> best equity";
        }
        if (fPunishChanged)
            pbp->nPunishChanged++;
    }

    if (pbp->fDebug) {
        unsigned int k;

        if (pbp->rPunishThreshold >= 0.0f)
            outputf("[%s] punish stats: %u decisions, rule fired %u, best move differed %u%s\n",
                    pbp->szName, pbp->nPunishMoves, pbp->nPunishFired, pbp->nPunishChanged,
                    fPunished ? " (this move punished)" : "");
        outputf("[%s] %u candidate(s) at %u-ply, best equity %+.4f, %s:\n",
                pbp->szName, nCand, nMaxPly, rBestScore, szWhy);
        for (k = 0; k < n; ++k) {
            const move *pm = &pml->amMoves[k];
            const char *szNote = "";

            if (pm->esMove.ec.nPlies != nMaxPly)
                szNote = "  (not a candidate: lower ply)";
            else if (pbp->rMaxLoss >= 0.0f && rBestScore - pm->rScore > pbp->rMaxLoss + TIE_EPSILON)
                szNote = "  (over the loss limit)";

            char szShots[48] = "";

            if (anShots)
                g_snprintf(szShots, sizeof(szShots), "  shots %2d  direct %2d", anShots[k], anDirect[k]);
            outputf("  %c #%-2u %u-ply  loss %.4f  win %5.1f%%  gammon %5.1f%%  gammon-loss %5.1f%%  bg-loss %5.1f%%%s%s\n",
                    (int) k == iChosen ? '*' : ' ', k, (unsigned int) pm->esMove.ec.nPlies,
                    rBestScore - pm->rScore,
                    100.0f * pm->arEvalMove[OUTPUT_WIN], 100.0f * pm->arEvalMove[OUTPUT_WINGAMMON],
                    100.0f * pm->arEvalMove[OUTPUT_LOSEGAMMON], 100.0f * pm->arEvalMove[OUTPUT_LOSEBACKGAMMON],
                    szShots, szNote);
        }
        if (szRolloutReport)
            outputf("%s", szRolloutReport);
    }

    g_free(szRolloutReport);
    g_free(anShots);
    g_free(anDirect);
    g_free(aiTier);
    g_free(aiAllowed);
    g_free(aiCand);
    return iChosen;
}
