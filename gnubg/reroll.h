/*
 * reroll.h -- "Re-roll" dice mode
 *
 * After a human player has rolled (not the opening roll), he may throw the dice away and
 * roll again, REROLLS_PER_GAME times per player and game. The new roll is final.
 * See docs/reroll_design.txt.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef REROLL_H
#define REROLL_H

#include "backgammon.h"

#define REROLLS_PER_GAME 3

/* TRUE when the Re-roll dice mode is on */
extern int fReroll;

/* Switch the mode on or off ("set reroll on|off"). Switching on selects ISAAC and switches
 * Shark Bite and the old cheat mode off. */
extern void RerollEnable(int fEnable);

/* TRUE while a match is in progress: the dice type (Normal / Shark Bite / Re-roll / manual dice / dice manipulation) can not
 * be changed in the GUI then. Free when no match exists, when it is over, and for a money session between games. */
extern int DiceTypeLocked(void);

/* Re-rolls player fPlayer (0 or 1) has left in the current game: REROLLS_PER_GAME minus the
 * played rolls flagged as re-rolled up to the current move of the current game record. The
 * counters are therefore always consistent with Undo / navigation / loaded games. */
extern int RerollsLeft(int fPlayer);

/* The ONE bot rule (same for all computer players): does the computer player fPlayer want to throw
 * away the roll anDice and roll again? Called only when the mode is on and the player has re-rolls
 * left. TRUE when the analysis luck of the roll is "unlucky" or "very unlucky". */
extern int ComputerWantsReroll(int fPlayer, const unsigned int anDice[2]);

/* player whose computer re-roll is not yet in the game record (counts as used), or -1 */
extern int iBotRerollPending;
#endif
