/*
 * botpersona.h -- bot personality ("profile") support
 *
 * A personality lets a GNU Backgammon computer player choose among the
 * moves that GNU has already analysed using rules read from an INI file
 * (for example: "play the move with the highest gammon chance, but never
 * lose more than 0.30 equity").
 *
 * The existing evaluation and move generation are not touched: GNU
 * analyses the position as usual and this module only decides WHICH of
 * the analysed moves is actually played.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef BOTPERSONA_H
#define BOTPERSONA_H

#include <glib.h>

#include "eval.h"

typedef struct _botpersona botpersona;

/* One entry of the bots folder (for the Players window). szError is NULL when
 * the file loaded fine; otherwise it explains why not. */
typedef struct {
    char *szFile;               /* file name without folder / extension */
    char *szName;
    char *szTitle;
    char *szDescription;
    char *szError;
    double rSortPr;             /* [identity] sort_pr (list order), -1 when not set */
} botlistentry;

/* The folder with the personality files (see botpersona.c); free with g_free. */
extern char *BotPersonaFolder(void);

/* All personality files of that folder, sorted by file name: a GList of
 * botlistentry. Free with BotPersonaListFree. */
extern GList *BotPersonaList(void);
extern void BotPersonaListFree(GList * list);

/* Load botlar/<szName>.ini (the folder can be set with the environment
 * variable GNUBG_BOTLAR). Returns NULL on failure and, if pszError is not
 * NULL, a newly allocated error message (free with g_free). */
extern botpersona *BotPersonaLoad(const char *szName, char **pszError);

extern void BotPersonaFree(botpersona * pbp);

/* name of the INI file without folder and extension */
extern const char *BotPersonaFileName(const botpersona * pbp);

/* [kimlik] texts (never NULL, may be empty) */
extern const char *BotPersonaDisplayName(const botpersona * pbp);
extern const char *BotPersonaTitle(const botpersona * pbp);
extern const char *BotPersonaDescription(const botpersona * pbp);

/* the background evaluation (ply and move filter) used to analyse the
 * candidate moves of this personality */
extern void BotPersonaGetEval(const botpersona * pbp, evalcontext * pec,
                              movefilter aamf[MAX_FILTER_PLIES][MAX_FILTER_PLIES]);

/* Cube personality.
 *
 * BotPersonaCubePly: [analysis] cube_ply (0-4), or -1 when the file does not
 * set it (then the player's own cube evaluation setting is left alone).
 *
 * BotPersonaHasCubeRules: the [cube] section changes double or take decisions.
 * BotPersonaCubeRulesApply: the rules are active in this position (they are
 * switched off in race / bearoff positions when best_cube_in_race = yes).
 *
 * arDouble is the array filled by FindCubeDecision(). Both functions only
 * decide; the caller must handle dead / unavailable cubes itself. */
extern int BotPersonaCubePly(const botpersona * pbp);
/* [cube] cube_noise: standard deviation of the noise added to the bot's cube
 * evaluation while it makes its cube decisions (0 = none; NULL is allowed). */
extern float BotPersonaCubeNoise(const botpersona * pbp);
extern int BotPersonaHasCubeRules(const botpersona * pbp);
extern int BotPersonaCubeRulesApply(const botpersona * pbp, ConstTanBoard anBoard, bgvariation bgv);
extern int BotPersonaWantsDouble(const botpersona * pbp, const float arDouble[4], int fRedouble);
extern int BotPersonaWantsTake(const botpersona * pbp, const float arDouble[4]);

/* Choose a move. pml must be sorted best-first (RefreshMoveList), pci is
 * the cube info of the player on roll and anBoard the position before the
 * move (used to detect race / bearoff positions; may be NULL). Returns the
 * index into pml->amMoves of the move to play. */
extern int BotPersonaChooseMove(botpersona * pbp, const movelist * pml, const cubeinfo * pci,
                                ConstTanBoard anBoard, int fPunish);

/* Mistake punisher ([checker_play] punish_opponent_error): the threshold, or -1 when
 * the rule is off. The caller measures the opponent's last checker error and passes
 * fPunish = (error >= threshold) to BotPersonaChooseMove, which then plays the best
 * move. BotPersonaPunishLog writes the debug line (only when debug = yes). */
extern float BotPersonaPunishThreshold(const botpersona * pbp);
extern void BotPersonaPunishLog(const botpersona * pbp, float rError, int fFire);

#endif
