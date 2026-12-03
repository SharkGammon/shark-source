/*
 * reroll.c -- "Re-roll" dice mode
 *
 * See reroll.h and docs/reroll_design.txt. The flow of a re-roll (pending state, the
 * "reroll" and "confirmroll" commands) lives in play.c next to CommandRoll(); this file holds
 * the setting, the counters and the hook for computer players.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#include "config.h"
#include "backgammon.h"

#include <glib.h>

#include "analysis.h"
#include "reroll.h"
#include "sharkbite.h"
#include "dice.h"

int fReroll = FALSE;

extern void
RerollEnable(int fEnable)
{
    if (fEnable) {
        if (rngCurrent != RNG_ISAAC) {
            char sz[1] = "";

            SetRNG(&rngCurrent, rngctxCurrent, RNG_ISAAC, sz);
        }
        fCheat = FALSE;
        fSharkBite = FALSE;
        fReroll = TRUE;
        outputl(_("Re-roll dice mode is enabled."));
    } else {
        RerollFinishPending();
        fReroll = FALSE;
        outputl(_("Re-roll dice mode is disabled."));
    }
}

extern int
DiceTypeLocked(void)
{
    if (!plGame || ms.gs == GAME_NONE)
        return FALSE;               /* no match / game exists */
    if (ms.nMatchTo && (ms.anScore[0] >= ms.nMatchTo || ms.anScore[1] >= ms.nMatchTo) && ms.gs != GAME_PLAYING)
        return FALSE;               /* the match is over */
    if (!ms.nMatchTo && ms.gs != GAME_PLAYING)
        return FALSE;               /* money session between games */
    return TRUE;
}

extern int
RerollsLeft(int fPlayer)
{
    int nUsed = 0;
    listOLD *pl;

    if (!plGame || !plLastMove)
        return REROLLS_PER_GAME;

    for (pl = plGame->plNext; pl->p; pl = pl->plNext) {
        const moverecord *pmr = (const moverecord *) pl->p;

        if ((pmr->mt == MOVE_NORMAL || pmr->mt == MOVE_SETDICE) && pmr->fPlayer == fPlayer && pmr->fRerolled)
            nUsed++;
        if (pl == plLastMove)
            break;
    }
    if (iBotRerollPending == fPlayer)
        nUsed++;
    return nUsed >= REROLLS_PER_GAME ? 0 : REROLLS_PER_GAME - nUsed;
}

/* BOT-ONLY threshold (easy to change): a computer re-rolls when the luck of its roll is at or below minus this value
 * (same luck value as the analysis, cubeful 0-ply). It is NOT the analysis' Unlucky / Very unlucky threshold
 * (arLuckLevel), which stays unchanged. */
#define BOT_REROLL_LUCK 0.20f

/* a computer re-rolled and its move record (which carries the flag) does not exist yet: -1 = none */
int iBotRerollPending = -1;

extern int
ComputerWantsReroll(int fPlayer, const unsigned int *anDice)
{
    /* The rule for ALL computer players: re-roll when the roll is "unlucky" or "very unlucky", using exactly
     * the luck of the analysis (LuckAnalysis: best move of this roll minus the mean over all rolls, 0-ply
     * cubeful, with the cube and match score of the position) and its thresholds (arLuckLevel). */
    float rLuck;
    int fWant;

    if (fPlayer != ms.fTurn || anDice[0] < 1 || anDice[0] > 6 || anDice[1] < 1 || anDice[1] > 6)
        return FALSE;

    rLuck = LuckAnalysis((ConstTanBoard) ms.anBoard, (int) anDice[0], (int) anDice[1], &ms);
    if (rLuck == ERR_VAL)
        return FALSE;
    fWant = (rLuck <= -BOT_REROLL_LUCK);
    return fWant;
}
