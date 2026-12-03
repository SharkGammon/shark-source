/*
 * Copyright (C) 2002-2003 Joern Thyssen <jthyssen@dk.ibm.com>
 * Copyright (C) 2004-2021 the AUTHORS
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#ifndef GTKCHEQUER_H
#define GTKCHEQUER_H

#include "backgammon.h"

typedef struct {
    GtkWidget *pwMoves;         /* the movelist */
    GtkWidget *pwRollout, *pwRolloutSettings;   /* rollout buttons */
    GtkWidget *pwEval, *pwEvalSettings; /* evaluation buttons */
    GtkWidget *pwMove;          /* move button */
    GtkWidget *pwCopy;          /* copy button */
    GtkWidget *pwEvalPly;       /* predefined eval buttons */
    GtkWidget *pwRolloutPresets;        /* predefined Rollout buttons */
    GtkWidget *pwShow;          /* button for showing moves */
    GtkWidget *pwTempMap;       /* button for showing temperature map */
    GtkWidget *pwCmark;         /* button for marking */
    GtkWidget *pwScoreMap;      /* button for showing move score map */
    GtkWidget *pwArrows;        /* check box: draw arrows for the selected move on the board */
    moverecord *pmr;
    movelist *pml;
    int fButtonsValid;
    int fDestroyOnMove;
    unsigned int *piHighlight;
    int fDetails;
    int hist;
    unsigned int nRowsShown;    /* Hint window for normal users: how many moves are listed (3, or 10 after "Show more"); 0 = all */
    GtkWidget *pwShowMore;      /* Hint window: the "Show more" / "Show fewer" button (or NULL) */
} hintdata;

extern GtkWidget *CreateMoveList(moverecord * pmr,
                                 int fButtonsValid, int fDestroyOnMove, int fDetails, int hist);

extern int
 CheckHintButtons(hintdata * phd);

extern void MoveListRefreshSize(void);
extern void MoveListRolloutShown(GtkWidget * pwMoveAnalysis, GtkWidget * pwParent);     /* roll out the shown moves */
extern GtkWidget *pwDetails;
extern int showMoveListDetail;
extern int nAnalysisMovesShown;  /* moves shown in the analysis card, 0 = all (set gui analysismoves) */
extern int fShowMoveArrows;     /* draw arrows for the selected move list row (set gui movearrows) */

#endif
