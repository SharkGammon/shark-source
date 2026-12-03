/*
 * sharkbite.h -- "Shark Bite" special dice mode
 *
 * After a player has played a checker move, the move is evaluated in the
 * background (2-ply). If it was a mistake, the NEXT roll of the opponent is
 * drawn from a restricted pool of the opponent's best rolls (see
 * docs/special_dice_design.txt). Cube decisions never matter.
 *
 * Settings live in shark_bite.ini (in the folder above the bots folder).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef SHARKBITE_H
#define SHARKBITE_H

#include "backgammon.h"
#include "dice.h"

/* TRUE when Shark Bite is the active dice mode */
extern int fSharkBite;

/* Roll for player fTurn on the current position (anBoard is the board of the
 * player on roll). Same contract as GetDice() in play.c: returns < 0 on error. */
extern int SharkBiteRoll(unsigned int anDice[2], rng * prng, rngcontext * rngctx, TanBoard anBoard);

/* Set by SharkBiteRoll(): rank (1..21, 1 = best roll) of the roll just made when Shark Bite picked it from a pool,
 * else 0.  Valid right after the call; play.c copies it to the move record (moverecord.nSharkBite). */
extern unsigned int nSharkBiteRank;

/* Switch the mode on or off ("set sharkbite on|off"). Switching on selects ISAAC. */
extern void SharkBiteEnable(int fEnable);
extern void SharkBiteVerify(void);

#endif
