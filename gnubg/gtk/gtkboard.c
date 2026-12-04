/*
 * Copyright (C) 2000-2003 Gary Wong <gtw@gnu.org>
 * Copyright (C) 2002-2022 the AUTHORS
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

/*! \file gtkboard.c
 * \brief gtk board for playing in the GUI
 */

#include "config.h"
#include "gtklocdefs.h"

#include <glib.h>
#include <glib/gstdio.h>
#include <gtk/gtk.h>
#include <isaac.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backgammon.h"
#include "reroll.h"
#include "drawboard.h"
#include "gtkboard.h"
#include "gtkgame.h"
#include "gtkfile.h"
#include "gtkchequer.h"
#include "gtk-multiview.h"
#include "gtkprefs.h"
#include "gtkutil.h"
#include "positionid.h"
#include "render.h"
#include "renderprefs.h"
#include "sound.h"
#include "matchid.h"
#include "boardpos.h"
#include "matchequity.h"
#include "gtktoolbar.h"
#include "boarddim.h"
#include "multithread.h"

#if defined(USE_BOARD3D)
#include "inc3d.h"
#endif

/* minimum time in milliseconds before a drag to the
 * same point is considered a real drag rather than a click */
#define CLICK_TIME 450
/* After this time show drag target help */
#define HINT_TIME 150


animation animGUI = ANIMATE_SLIDE;
int fGUIBeep = FALSE;           /* (no effect any more, see board_beep) */
int fGUIHighDieFirst = TRUE;
int fGUIIllegal = FALSE;
int fShowIDs = TRUE;
GuiShowPips gui_show_pips = GUI_SHOW_PIPS_EPC;
int fGUIDragTargetHelp = TRUE;
int fGUIGrayEdit = TRUE;

unsigned int nGUIAnimSpeed = 4;
int animate_player, *animate_move_list, animation_finished = TRUE;

#if GTK_CHECK_VERSION(3,0,0)
static GtkBoxClass *parent_class = NULL;
#else
static GtkVBoxClass *parent_class = NULL;
#endif

typedef struct {
    unsigned char *TTachDice[2], *TTachPip[2], *TTachGrayDice[1], *TTachGrayPip[1];
    BoardData *bd;
    manualDiceType mdt;
} SetDiceData;
/* todo - tidy set cube like above */
static unsigned char *TTachCube, *TTachCubeFaces;

static randctx rctx;
#define RAND irand( &rctx )

static gint board_set(Board * board, gchar * board_text, gint resigned, gint cube_use);
static void InitialPos(BoardData * bd);

/* ---- SHARK position editor ("Edit position") ----------------------------------------------------------------------
 * While editing, the board shows a position of its own: bd->points plus the values below.  Nothing of the game in the
 * program is touched (no "set board" and the like), so "Back to the game" is just ShowBoard().  Positive points are the
 * bottom player's checkers, negative the top player's, whoever is on roll.  The 15 checkers of a colour are always
 * somewhere: on the board, on the bar, or (the rest) in the bear-off tray. */
typedef struct {
    gint points[28];
    gint fMove;                 /* player on roll: 0 = top, 1 = bottom */
    guint dice[2];              /* 0 = not set */
    gint nCube;                 /* cube value 1, 2, 4, ... */
    gint fCubeOwner;            /* -1 centre, 0 top, 1 bottom */
} EditSnap;

#define EDIT_UNDO_MAX 200
typedef struct {
    gboolean active;
    gint colour;                /* checkers added by a click: 1 = bottom player's, -1 = top player's */
    gint fMove;
    guint dice[2];
    gint nCube;
    gint fCubeOwner;
    gint nUndo, nRedo;
    EditSnap undo[EDIT_UNDO_MAX], redo[EDIT_UNDO_MAX];
    GtkWidget *panel, *status, *bAnalyze, *bUndo, *bRedo;
    GtkWidget *bColour[2];      /* [0] top player's checkers, [1] bottom player's */
    GtkWidget *bRoll[2];
    GtkWidget *cDie[2], *cCube, *cOwner;
    gboolean fBusy;             /* the panel is being set from the state: ignore its signals */
} EditState;
static EditState ed;

#if GTK_CHECK_VERSION(3,0,0)
/* default orientation is horizontal, set to vertical in board_init() */
G_DEFINE_TYPE(Board, board, GTK_TYPE_BOX)
#else
G_DEFINE_TYPE(Board, board, GTK_TYPE_VBOX)
#endif

static gboolean inPreviewWindow = FALSE;

extern GtkWidget *
board_new(renderdata * prd, gboolean inPreview)
{
    inPreviewWindow = inPreview;

    /* Create widget */
    GtkWidget *board = g_object_new(TYPE_BOARD, NULL);

    /* Initialize board data members */
    BoardData *bd = BOARD(board)->board_data;
    bd->rd = prd;
    bd->rd->nSize = (unsigned int) -1;

    bd->jacoby_flag = ms.fJacoby = fJacoby;
    bd->crawford_game = 0;
    bd->cube = 1;
    bd->cube_use = 0;
    bd->doubled = 0;
    bd->cube_owner = 0;
    bd->resigned = 0;
    bd->diceShown = DICE_BELOW_BOARD;
    bd->grayBoard = FALSE;
    bd->turn = 0;

    bd->x_dice[0] = bd->y_dice[0] = 0;
    bd->x_dice[1] = bd->y_dice[1] = 0;

    InitialPos(bd);

    bd->move_list.cMoves = 0;

    return board;
}

static void
InitialPos(BoardData * bd)
{                               /* Set up initial board position */
    int ip[] = { 0, -2, 0, 0, 0, 0, 5, 0, 3, 0, 0, 0, -5, 5, 0, 0, 0, -3, 0, -5, 0, 0, 0, 0, 2, 0, 0, 0 };
    memcpy(bd->points, ip, sizeof(bd->points));
#if defined(USE_BOARD3D)
    if (widget3dValid)
        updatePieceOccPos(bd, bd->bd3d);
#endif
}

extern void
InitBoardPreview(BoardData * bd)
{
    /* Show set position */
    InitialPos(bd);
    bd->cube_use = 1;
    bd->crawford_game = 0;
    bd->jacoby_flag = ms.fJacoby;
    bd->doubled = bd->cube_owner = bd->cube = 0;
    bd->resigned = 0;
    bd->diceShown = DICE_ON_BOARD;
    bd->diceRoll[0] = 4;
    bd->diceRoll[1] = 3;
    bd->colour = bd->turn = 1;
}

static int
intersects(int x0, int y0, int cx0, int cy0, int x1, int y1, int
           cx1, int cy1)
{

    return (y1 + cy1 > y0) && (y1 < y0 + cy0) && (x1 + cx1 > x0) && (x1 < x0 + cx0);
}

/* The original program beeped on illegal input (a click on the wrong place, a move that is not allowed...).
 * SHARK is silent here (user's choice): no error sounds at all.  The old setting "set gui beep" is still read and
 * saved but has no effect. */
static void
board_beep(BoardData * UNUSED(bd))
{
}

extern void
read_board(BoardData * bd, TanBoard points)
{

    gint i;

    for (i = 0; i < 24; i++) {
        points[bd->turn <= 0][i] = bd->points[24 - i] < 0 ? abs(bd->points[24 - i]) : 0;
        points[bd->turn > 0][i] = bd->points[i + 1] > 0 ? abs(bd->points[i + 1]) : 0;
    }

    points[bd->turn <= 0][24] = abs(bd->points[0]);
    points[bd->turn > 0][24] = abs(bd->points[25]);
}


static void
write_points(gint points[28], const gint turn, const gint nchequers, TanBoard anBoard)
{

    gint i;
    gint anOff[2];
    TanBoard an;

    memcpy(an, anBoard, sizeof an);

    if (turn < 0)
        SwapSides(an);

    for (i = 0; i < 28; ++i)
        points[i] = 0;

    /* Opponent on bar */
    points[0] = -(int) an[0][24];

    /* Board */
    for (i = 0; i < 24; i++) {
        if (an[1][i])
            points[i + 1] = an[1][i];
        if (an[0][i])
            points[24 - i] = -(int) an[0][i];
    }

    /* Player on bar */
    points[25] = an[1][24];

    anOff[0] = anOff[1] = nchequers;
    for (i = 0; i < 25; i++) {
        anOff[0] -= an[0][i];
        anOff[1] -= an[1][i];
    }

    points[26] = anOff[1];
    points[27] = -anOff[0];

}

static void
write_board(BoardData * bd, TanBoard anBoard)
{

    write_points(bd->points, bd->turn, bd->nchequers, anBoard);

}

static void
chequer_position(int point, int chequer, int *px, int *py)
{

    ChequerPosition(fClockwise, point, chequer, px, py);

}

static void
point_area(BoardData * bd, int n, int *px, int *py, int *pcx, int
           *pcy)
{

    PointArea(fClockwise, bd->rd->nSize, n, px, py, pcx, pcy);

}

static void
resign_position(BoardData * bd, int *px, int *py, int *porient)
{

    ResignPosition(bd->resigned, px, py, porient);

}

static void
RenderArea(BoardData * bd, unsigned char *puch, int x, int y, int
           cx, int cy)
{

    TanBoard anBoard;
    unsigned int anDice[2];
    int anOff[2], anDicePosition[2][2], anCubePosition[2], anArrowPosition[2], nOrient;
    int anResignPosition[2], nResignOrientation;

    read_board(bd, anBoard);
    if (bd->colour != bd->turn)
        SwapSides(anBoard);
    anOff[0] = -bd->points[27];
    anOff[1] = bd->points[26];
    anDice[0] = bd->diceRoll[0];
    anDice[1] = bd->diceRoll[1];
    anDicePosition[0][0] = bd->x_dice[0];
    anDicePosition[0][1] = bd->y_dice[0];
    anDicePosition[1][0] = bd->x_dice[1];
    anDicePosition[1][1] = bd->y_dice[1];
    CubePosition(bd->crawford_game, bd->cube_use, bd->doubled, bd->cube_owner, fClockwise,
                 &anCubePosition[0], &anCubePosition[1], &nOrient);
    resign_position(bd, anResignPosition, anResignPosition + 1, &nResignOrientation);
    ArrowPosition(fClockwise, bd->turn, bd->rd->nSize, &anArrowPosition[0], &anArrowPosition[1]);
    /* the point numbers follow the player on roll; before the opening roll nobody is on roll: normal numbering */
    bd->rd->fDynamicLabels = (bd->turn != 0);
    CalculateArea(bd->rd, puch, cx * 3, &bd->ri, anBoard, anOff,
                  anDice, anDicePosition, bd->colour == bd->turn,
                  anCubePosition, LogCube(bd->cube) + (bd->doubled != 0),
                  nOrient, anResignPosition,
                  abs(bd->resigned), nResignOrientation, anArrowPosition, bd->playing, bd->turn == 1, x, y, cx, cy,
                  bd);
}

static void
draw_rgb_image(cairo_t * cr, unsigned char *data, int x, int y, int width, int height)
{
    GdkPixbuf *pixbuf;

    pixbuf = gdk_pixbuf_new_from_data(data, GDK_COLORSPACE_RGB, FALSE, 8, width, height, width * 3, NULL, NULL);
    gdk_cairo_set_source_pixbuf(cr, pixbuf, x, y);
    cairo_paint(cr);
    g_object_unref(pixbuf);
}

/* draw the centered chequer only, leave the remainder of the pixbuf in the background color */

static void
draw_rgb_image_radial_clip(cairo_t * cr, unsigned char *data, int x, int y, int width, int height, int radius)
{
    GdkPixbuf *pixbuf;

    pixbuf = gdk_pixbuf_new_from_data(data, GDK_COLORSPACE_RGB, FALSE, 8, width, height, width * 3, NULL, NULL);
    gdk_cairo_set_source_pixbuf(cr, pixbuf, x, y);
    cairo_arc(cr, (double)(x + width / 2), (double)(y + height / 2), (double)radius, 0.0, 2*M_PI);
    cairo_clip(cr);
    cairo_paint(cr);

    g_object_unref(pixbuf);
}


/* ---------------------------------------------------------------------
 * Move arrows
 *
 * Clicking a row of the analysis / hint move list draws arrows for that move
 * on the board without playing it (see HintUpdateArrows in gtkchequer.c).
 * The arrows are a cairo overlay drawn after the board image, so they follow
 * every redraw and resize.  The chequer positions come from the program's own
 * chequer_position() / convert_point(), the same ones used by the chequer
 * slide animation, so arrows line up with the chequers.
 *
 * Rules: one arrow per leg of the move (anMove pair), so 24/20/16 gets two
 * arrows; a hit leg gets a star at its destination; bar entry starts at the
 * bar; bearing off ends in the bear-off tray.  Several chequers leaving or
 * arriving at the same point use different chequer slots of that point.
 * The arrows are only drawn while the board still shows the position the
 * move belongs to (position, player on roll and chequer count compared).
 *
 * Debugging: with the environment variable GNUBG_ARROW_DEBUG set, the
 * coordinates are written to stderr whenever arrows are set; the command
 * "show movearrows <move>" prints them for any move in the current position.
 * --------------------------------------------------------------------- */

#define MAX_ARROW_LEGS 4

typedef struct {
    double xs, ys, xe, ye;      /* start and end (chequer centres), board units */
    int dFrom, dTo;             /* point numbers as in BoardData.points[] (0 and 25 = bars, 26/27 = trays) */
    int slotFrom, slotTo;       /* chequer position on the point (1 = nearest the board edge) */
    int fHit;                   /* leg hits a blot on its destination */
} arrowleg;

static struct {
    gboolean fActive;
    int player;                 /* player on roll (ms.fMove) when the arrows were set */
    TanBoard anBoard;           /* position before the move, player on roll = [1] */
    int anMove[8];
} moveArrows;

/* colour of the arrows: blue by default, the rating colour of the move when set by the move list */
static GdkRGBA arrowRGBA = { 0.05, 0.45, 0.95, 0.80 };

static int
arrow_own_chequers(const gint points[28], const int d, const int colour)
{
    return (points[d] * colour > 0) ? abs(points[d]) : 0;
}

/* Work out the arrow legs of a move.  Returns the number of legs. */
static int
move_arrows_layout(ConstTanBoard anBoardIn, const int player, const int nchequers, const int anMove[8], arrowleg * legs)
{
    gint points[28];
    TanBoard anBoard;
    const int colour = player ? 1 : -1;
    int aiFrom[MAX_ARROW_LEGS], aiTo[MAX_ARROW_LEGS], aiPrev[MAX_ARROW_LEGS], afFeeds[MAX_ARROW_LEGS];
    int anDepart[28], anArrive[28];
    int i, j, nLegs;

    memcpy(anBoard, anBoardIn, sizeof(anBoard));
    write_points(points, player ? 1 : -1, nchequers, anBoard);

    for (i = 0; i < MAX_ARROW_LEGS && anMove[2 * i] >= 0; i++) {
        aiFrom[i] = anMove[2 * i];
        aiTo[i] = anMove[2 * i + 1];
        legs[i].dFrom = (int) convert_point(aiFrom[i], player);
        legs[i].dTo = (int) convert_point(aiTo[i], player);
        legs[i].fHit = aiTo[i] >= 0 && aiTo[i] <= 23 && anBoard[0][23 - aiTo[i]] == 1;
        aiPrev[i] = -1;
        afFeeds[i] = 0;
    }
    nLegs = i;

    /* a leg that starts where another leg ended moves the same chequer on (24/20/16) */
    for (i = 0; i < nLegs; i++)
        for (j = 0; j < nLegs; j++)
            if (j != i && aiPrev[i] < 0 && !afFeeds[j] && aiTo[j] >= 0 && aiTo[j] == aiFrom[i]) {
                aiPrev[i] = j;
                afFeeds[j] = 1;
                break;
            }

    memset(anDepart, 0, sizeof(anDepart));
    memset(anArrive, 0, sizeof(anArrive));

    /* ends first: the next free chequer positions on the destination point */
    for (j = 0; j < nLegs; j++) {
        const int d = legs[j].dTo;
        const int nBase = legs[j].fHit ? 0 : arrow_own_chequers(points, d, colour);
        int x, y;

        legs[j].slotTo = nBase + 1 + (afFeeds[j] ? 0 : anArrive[d]++);
        chequer_position(d, legs[j].slotTo, &x, &y);
        legs[j].xe = x + CHEQUER_WIDTH / 2.0;
        legs[j].ye = y + CHEQUER_HEIGHT / 2.0;
    }

    /* then the starts: the topmost chequers of the source point, or the end of the previous leg */
    for (i = 0; i < nLegs; i++) {
        if (aiPrev[i] >= 0) {
            legs[i].slotFrom = legs[aiPrev[i]].slotTo;
            legs[i].xs = legs[aiPrev[i]].xe;
            legs[i].ys = legs[aiPrev[i]].ye;
        } else {
            const int d = legs[i].dFrom;
            int x, y;

            legs[i].slotFrom = arrow_own_chequers(points, d, colour) - anDepart[d]++;
            if (legs[i].slotFrom < 1)
                legs[i].slotFrom = 1;
            chequer_position(d, legs[i].slotFrom, &x, &y);
            legs[i].xs = x + CHEQUER_WIDTH / 2.0;
            legs[i].ys = y + CHEQUER_HEIGHT / 2.0;
        }
    }

    return nLegs;
}

/* does the board still show the position the arrows belong to? */
static gboolean
move_arrows_board_matches(const BoardData * bd)
{
    gint points[28];
    TanBoard anBoard;

    if (bd->turn != (moveArrows.player ? 1 : -1))
        return FALSE;

    memcpy(anBoard, moveArrows.anBoard, sizeof(anBoard));
    write_points(points, bd->turn, bd->nchequers, anBoard);

    return memcmp(points, bd->points, sizeof(points)) == 0;
}

static void
move_arrows_dump(GString * gs, const int anMove[8], const arrowleg * legs, const int nLegs)
{
    int i;
    char sz[FORMATEDMOVESIZE];

    g_string_append_printf(gs, "move arrows: %s  (board units; pixels = units x nSize, chequer = %d x %d)\n",
                           FormatMove(sz, moveArrows.anBoard, anMove), CHEQUER_WIDTH, CHEQUER_HEIGHT);
    for (i = 0; i < nLegs; i++)
        g_string_append_printf(gs,
                               "  leg %d: %2d -> %2d  point %2d slot %d (%.1f, %.1f) -> point %2d slot %d (%.1f, %.1f)%s\n",
                               i + 1, anMove[2 * i] + 1, anMove[2 * i + 1] + 1,
                               legs[i].dFrom, legs[i].slotFrom, legs[i].xs, legs[i].ys,
                               legs[i].dTo, legs[i].slotTo, legs[i].xe, legs[i].ye, legs[i].fHit ? "  HIT" : "");
}

static void
board_arrows_redraw(void)
{
    if (pwBoard && GTK_IS_WIDGET(pwBoard)) {
        BoardData *bd = BOARD(pwBoard)->board_data;

        if (bd && bd->drawing_area && GTK_IS_WIDGET(bd->drawing_area))
            gtk_widget_queue_draw(bd->drawing_area);
    }
}

extern void
board_clear_move_arrows(void)
{
    if (!moveArrows.fActive)
        return;
    moveArrows.fActive = FALSE;
    board_arrows_redraw();
}

extern void
board_set_move_arrows_coloured(const int anMove[8], const char *szColour)
{
    if (ms.gs != GAME_PLAYING || (ms.fMove != 0 && ms.fMove != 1) || anMove[0] < 0) {
        board_clear_move_arrows();
        return;
    }

    if (!szColour || !gdk_rgba_parse(&arrowRGBA, szColour)) {
        arrowRGBA.red = 0.05;
        arrowRGBA.green = 0.45;
        arrowRGBA.blue = 0.95;
    }
    arrowRGBA.alpha = 0.90;

    moveArrows.fActive = TRUE;
    moveArrows.player = ms.fMove;
    memcpy(moveArrows.anBoard, msBoard(), sizeof(moveArrows.anBoard));
    memcpy(moveArrows.anMove, anMove, sizeof(moveArrows.anMove));

    if (getenv("GNUBG_ARROW_DEBUG")) {
        const char *szLog = getenv("GNUBG_ARROW_DEBUG");        /* "1" = stderr, anything else = log file to append to */
        arrowleg legs[MAX_ARROW_LEGS];
        BoardData *bd = (pwBoard && GTK_IS_WIDGET(pwBoard)) ? BOARD(pwBoard)->board_data : NULL;
        int nLegs = move_arrows_layout((ConstTanBoard) moveArrows.anBoard, moveArrows.player,
                                       bd ? bd->nchequers : anChequers[ms.bgv], anMove, legs);
        GString *gs = g_string_new(NULL);

        move_arrows_dump(gs, anMove, legs, nLegs);
        g_string_append_printf(gs, "  board matches position: %s, nSize %u, clockwise %d\n",
                               (bd && move_arrows_board_matches(bd)) ? "yes" : "NO (arrows will not be drawn)",
                               (bd && bd->rd) ? bd->rd->nSize : 0, fClockwise);
        if (strcmp(szLog, "1")) {
            FILE *pf = fopen(szLog, "a");

            if (pf) {
                fputs(gs->str, pf);
                fclose(pf);
            }
        } else
            g_printerr("%s", gs->str);
        g_string_free(gs, TRUE);
    }

    board_arrows_redraw();
}

extern void
board_set_move_arrows(const int anMove[8])
{
    board_set_move_arrows_coloured(anMove, NULL);
}

static void move_arrows_debug_png(const arrowleg * legs, const int nLegs);

/* debug command: show movearrows <move> -- coordinates for a move in the current position */
extern void
CommandShowMoveArrows(char *sz)
{
    int anMove[8];
    arrowleg legs[MAX_ARROW_LEGS];
    int nLegs, nParsed, i;
    GString *gs;

    if (ms.gs != GAME_PLAYING) {
        outputl(_("No game in progress."));
        return;
    }
    if (!sz || !*sz || (nParsed = ParseMove(sz, anMove)) < 1) {
        outputl(_("Usage: show movearrows <move>, for example: show movearrows 24/20 13/9"));
        return;
    }
    /* ParseMove returns the numbers as typed (bar = 25, off = 0); move lists use 0-based points */
    for (i = 0; i < 2 * nParsed; i++)
        anMove[i]--;
    for (; i < 8; i++)
        anMove[i] = -1;

    memcpy(moveArrows.anBoard, msBoard(), sizeof(moveArrows.anBoard));
    nLegs = move_arrows_layout((ConstTanBoard) moveArrows.anBoard, ms.fMove, anChequers[ms.bgv], anMove, legs);

    gs = g_string_new(NULL);
    move_arrows_dump(gs, anMove, legs, nLegs);
    output(gs->str);
    g_string_free(gs, TRUE);
    move_arrows_debug_png(legs, nLegs);

    /* with the GUI running, also draw them on the board (as a click on a move list row does) */
    if (fX)
        board_set_move_arrows(anMove);
}

static void
draw_arrow_shape(cairo_t * cr, const double xs, const double ys, const double xe, const double ye, const double D)
{
    const double len = hypot(xe - xs, ye - ys);
    double ux, uy, nx, ny, hl, hw, sw, tx, ty;

    if (len < 1.0)
        return;

    ux = (xe - xs) / len;
    uy = (ye - ys) / len;
    nx = -uy;
    ny = ux;
    sw = 0.045 * D;             /* half width of the shaft (thin, like the arrows of the modern sites) */
    hw = 0.20 * D;              /* half width of the head */
    hl = 0.42 * D;              /* length of the head */
    if (hl > 0.6 * len)
        hl = 0.6 * len;
    tx = xe - ux * 0.12 * D;    /* tip: just short of the centre of the destination chequer */
    ty = ye - uy * 0.12 * D;

    cairo_new_path(cr);
    cairo_move_to(cr, xs + nx * sw, ys + ny * sw);
    cairo_line_to(cr, tx - ux * hl + nx * sw, ty - uy * hl + ny * sw);
    cairo_line_to(cr, tx - ux * hl + nx * hw, ty - uy * hl + ny * hw);
    cairo_line_to(cr, tx, ty);
    cairo_line_to(cr, tx - ux * hl - nx * hw, ty - uy * hl - ny * hw);
    cairo_line_to(cr, tx - ux * hl - nx * sw, ty - uy * hl - ny * sw);
    cairo_line_to(cr, xs - nx * sw, ys - ny * sw);
    cairo_close_path(cr);

    /* white outline first, then the semi-transparent colour: readable on light and dark boards */
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.75);
    cairo_set_line_width(cr, 0.07 * D);
    cairo_stroke_preserve(cr);
    gdk_cairo_set_source_rgba(cr, &arrowRGBA);
    cairo_fill(cr);
}

static void
draw_hit_marker(cairo_t * cr, const double x, const double y, const double D)
{
    int i;

    cairo_new_path(cr);
    for (i = 0; i < 16; i++) {
        const double a = i * M_PI / 8.0;
        const double r = (i & 1) ? 0.12 * D : 0.26 * D;      /* whole star = about half a chequer */

        if (i)
            cairo_line_to(cr, x + r * sin(a), y - r * cos(a));
        else
            cairo_move_to(cr, x + r * sin(a), y - r * cos(a));
    }
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.95);
    cairo_set_line_width(cr, 0.08 * D);
    cairo_stroke_preserve(cr);
    cairo_set_source_rgba(cr, 0.90, 0.10, 0.10, 0.90);
    cairo_fill(cr);
}

/* draw the arrows of all legs; s = pixels per board unit */
static void
draw_arrow_legs(cairo_t * cr, const arrowleg * legs, const int nLegs, const double s)
{
    const double D = CHEQUER_WIDTH * s;
    int i;

    cairo_save(cr);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    for (i = 0; i < nLegs; i++)
        draw_arrow_shape(cr, legs[i].xs * s, legs[i].ys * s, legs[i].xe * s, legs[i].ye * s, D);
    for (i = 0; i < nLegs; i++)
        if (legs[i].fHit)
            draw_hit_marker(cr, legs[i].xe * s, legs[i].ye * s, D);
    cairo_restore(cr);
}

static void
draw_move_arrows(cairo_t * cr, BoardData * bd)
{
    arrowleg legs[MAX_ARROW_LEGS];
    int nLegs;

    if (!moveArrows.fActive || !fShowMoveArrows || !bd || !bd->rd || bd->rd->nSize == 0 || bd->drag_point >= 0)
        return;
    if (!move_arrows_board_matches(bd))
        return;

    nLegs = move_arrows_layout((ConstTanBoard) moveArrows.anBoard, moveArrows.player, bd->nchequers,
                               moveArrows.anMove, legs);
    draw_arrow_legs(cr, legs, nLegs, (double) bd->rd->nSize);
}

/* debug aid for "show movearrows": with GNUBG_ARROW_PNG_IN (a board image made by
 * "export position png") and GNUBG_ARROW_PNG_OUT set, the arrows are drawn with the real
 * drawing code onto a 3x enlarged copy of that image. */
static void
move_arrows_debug_png(const arrowleg * legs, const int nLegs)
{
    const char *szIn = getenv("GNUBG_ARROW_PNG_IN");
    const char *szOut = getenv("GNUBG_ARROW_PNG_OUT");
    GdkPixbuf *pb, *pbBig;
    cairo_surface_t *surface;
    cairo_t *cr;
    int w, h;

    if (!szIn || !szOut || !(pb = gdk_pixbuf_new_from_file(szIn, NULL)))
        return;

    w = gdk_pixbuf_get_width(pb) * 3;
    h = gdk_pixbuf_get_height(pb) * 3;
    pbBig = gdk_pixbuf_scale_simple(pb, w, h, GDK_INTERP_BILINEAR);
    surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cr = cairo_create(surface);
    gdk_cairo_set_source_pixbuf(cr, pbBig, 0, 0);
    cairo_paint(cr);
    draw_arrow_legs(cr, legs, nLegs, (double) w / BOARD_WIDTH);
    cairo_surface_write_to_png(surface, szOut);
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    g_object_unref(pbBig);
    g_object_unref(pb);
}

static void
board_draw_area(cairo_t * cr, gint x, gint y, gint cx, gint cy, BoardData * bd)
{
    unsigned char *puch;

    puch = malloc(cx * cy * 3);
    RenderArea(bd, puch, x, y, cx, cy);
    draw_rgb_image(cr, puch, x, y, cx, cy);
    free(puch);

#if defined(USE_BOARD3D)
    if (bd && display_is_2d(bd->rd)) {
#endif
        if (bd && bd->DragTargetHelp) {
            for (int i = 0; i <= 3; ++i) {
                if (bd->iTargetHelpPoints[i] != -1) {
                    int ptx, pty, ptcx, ptcy;
                    point_area(bd, bd->iTargetHelpPoints[i], &ptx, &pty, &ptcx, &ptcy);
                    cairo_save(cr);
                    cairo_set_source_rgba(cr, 0, 1, 0, 1.0); // Opaque green
                    cairo_set_line_width(cr, 2.0);
                    cairo_rectangle(cr, ptx + 1, pty + 1, ptcx - 2, ptcy - 2);
                    cairo_stroke(cr);
                    cairo_restore(cr);
                }
            }
        }
        draw_move_arrows(cr, bd);
#if defined(USE_BOARD3D)
    }
#endif
}

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
/* ---- Roll / Double / Take / Pass / Beaver buttons drawn ON the board (new interface) ----
 * They replace the toolbar buttons Accept, Reject and Double. They are painted by the board itself (a
 * separate widget would end up under the board's own window) in the half of the board where the dice
 * appear, and board_button_press passes clicks on them to board_action_run(). */
enum { ACT_ROLL, ACT_DOUBLE, ACT_TAKE, ACT_PASS, ACT_BEAVER, ACT_UNDO, ACT_REROLL, ACT_CONFIRM, NUM_ACT };

/* the buttons that stand in the middle of the LEFT half (Double, Undo and, in Re-roll mode, Re-roll) */
#define ACT_IS_LEFT(a) ((a) == ACT_DOUBLE || (a) == ACT_UNDO || (a) == ACT_REROLL)

/* Undo stands where Double stands (the middle of the left half) once a checker has been moved and the move is not
 * played yet */
static gboolean
board_undo_visible(BoardData * bd)
{
    return bd->nUndo > 0 && bd->playing && !ToolbarIsEditing(pwToolbar) && ms.gs == GAME_PLAYING
        && ap[ms.fTurn].pt == PLAYER_HUMAN && !GTKInReviewMode() && !bd->actionShow[ACT_DOUBLE];
}

static const char *
ActionLabel(int a)
{
    switch (a) {
    case ACT_ROLL:
        return _("Roll");
    case ACT_DOUBLE:
        return _("Double");
    case ACT_TAKE:
        return _("Take");
    case ACT_PASS:
        return _("Pass");
    case ACT_UNDO:
        return _("Undo");
    case ACT_REROLL:
        return _("Re-roll");
    case ACT_CONFIRM:
        return _("Confirm");
    default:
        return _("Beaver");
    }
}

static void
RoundedRectPath(cairo_t * cr, double x, double y, double w, double h)
{
    double r = h / 2;

    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, G_PI / 2);
    cairo_arc(cr, x + r, y + r, r, G_PI / 2, 3 * G_PI / 2);
    cairo_close_path(cr);
}

static void
board_draw_actions(cairo_t * cr, BoardData * bd, int height)
{
    int a, n = 0, total = 0, x, y, h, pad, gap, fontpx, xLeft = 0, xRight = 0;
    int w[NUM_ACT];
    PangoFontDescription *desc;
    PangoLayout *layout;

    bd->actionShow[ACT_UNDO] = board_undo_visible(bd);
    for (a = 0; a < NUM_ACT; a++) {
        bd->actionRect[a].width = 0;
        if (bd->actionShow[a])
            n++;
    }
    if (!n)
        return;

    fontpx = MAX(15, 2 * bd->rd->nSize);
    h = fontpx * 5 / 2;
    pad = fontpx * 3 / 2;
    gap = fontpx;

    desc = pango_font_description_from_string("Sans Bold");
    pango_font_description_set_absolute_size(desc, fontpx * PANGO_SCALE);
    layout = pango_cairo_create_layout(cr);
    pango_layout_set_font_description(layout, desc);

    for (a = 0; a < NUM_ACT; a++) {
        int tw, th;

        if (!bd->actionShow[a])
            continue;
        pango_layout_set_text(layout, ActionLabel(a), -1);
        pango_layout_get_pixel_size(layout, &tw, &th);
        w[a] = MAX(tw + 2 * pad, fontpx * 6);
        total += w[a];
    }
    /* Double always sits in the middle of the LEFT half of the board; Roll (or Take / Pass / Beaver) in the middle of
     * the RIGHT half: the two never stand side by side */
    {
        int nRight = 0, totalRight = 0, cxLeft = (BEAROFF_WIDTH + 3 * CHEQUER_WIDTH) * bd->rd->nSize;
        int cxRight = cxLeft + (6 * CHEQUER_WIDTH + BAR_WIDTH) * bd->rd->nSize;

        for (a = 0; a < NUM_ACT; a++)
            if (bd->actionShow[a] && !ACT_IS_LEFT(a)) {
                nRight++;
                totalRight += w[a];
            }
        if (nRight)
            totalRight += gap * (nRight - 1);
        xRight = cxRight - totalRight / 2;
        /* Double, Undo and Re-roll share the place in the middle of the left half (never shown together) */
        xLeft = bd->actionShow[ACT_DOUBLE] ? cxLeft - w[ACT_DOUBLE] / 2
            : bd->actionShow[ACT_REROLL] ? cxLeft - w[ACT_REROLL] / 2
            : bd->actionShow[ACT_UNDO] ? cxLeft - w[ACT_UNDO] / 2 : 0;
        (void) total;
    }
    y = (height - h) / 2;

    for (a = 0; a < NUM_ACT; a++) {
        int tw, th;
        gboolean fMain = (a == ACT_ROLL || a == ACT_TAKE || a == ACT_CONFIRM);
        gboolean fHover = (bd->actionHover == a + 1);

        if (!bd->actionShow[a])
            continue;
        x = ACT_IS_LEFT(a) ? xLeft : xRight;
        bd->actionRect[a].x = x;
        bd->actionRect[a].y = y;
        bd->actionRect[a].width = w[a];
        bd->actionRect[a].height = h;

        cairo_save(cr);
        RoundedRectPath(cr, x, y, w[a], h);
        if (fMain) {            /* the blue button gets darker, the white one light blue, under the pointer */
            if (fHover)
                cairo_set_source_rgb(cr, 0x0C / 255.0, 0x44 / 255.0, 0x7C / 255.0);
            else
                cairo_set_source_rgb(cr, 0x18 / 255.0, 0x5F / 255.0, 0xA5 / 255.0);
        } else if (fHover)
            cairo_set_source_rgb(cr, 0xE6 / 255.0, 0xF1 / 255.0, 0xFB / 255.0);
        else
            cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0x18 / 255.0, 0x5F / 255.0, 0xA5 / 255.0);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);

        pango_layout_set_text(layout, ActionLabel(a), -1);
        pango_layout_get_pixel_size(layout, &tw, &th);
        if (fMain)
            cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_move_to(cr, x + (w[a] - tw) / 2, y + (h - th) / 2);
        pango_cairo_show_layout(cr, layout);
        cairo_restore(cr);

        if (!ACT_IS_LEFT(a))
            xRight += w[a] + gap;
    }
    g_object_unref(layout);
    pango_font_description_free(desc);
}

static int
board_action_at(BoardData * bd, int x, int y)
{
    int a;

    for (a = 0; a < NUM_ACT; a++)
        if (bd->actionShow[a] && bd->actionRect[a].width > 0 &&
            x >= bd->actionRect[a].x && x < bd->actionRect[a].x + bd->actionRect[a].width &&
            y >= bd->actionRect[a].y && y < bd->actionRect[a].y + bd->actionRect[a].height)
            return a;
    return -1;
}

/* the pointer moved: the button under it (if any) is drawn in its hover colour, the pointer becomes a hand */
static void
board_action_hover(BoardData * bd, int x, int y)
{
    int h = board_action_at(bd, x, y) + 1;

    if (h != bd->actionHover) {
        GdkWindow *win = bd->drawing_area ? gtk_widget_get_window(bd->drawing_area) : NULL;

        bd->actionHover = h;
        if (win) {
            GdkCursor *cur = h ? gdk_cursor_new_from_name(gdk_window_get_display(win), "pointer") : NULL;

            gdk_window_set_cursor(win, cur);
            if (cur)
                g_object_unref(cur);
        }
        gtk_widget_queue_draw(bd->drawing_area);
    }
}

static gboolean
board_leave_notify(GtkWidget * UNUSED(pw), GdkEventCrossing * UNUSED(ev), BoardData * bd)
{
    board_action_hover(bd, -1, -1);
    return FALSE;
}
static void
board_action_run(int a)
{
    switch (a) {
    case ACT_ROLL:
        UserCommand("roll");
        break;
    case ACT_DOUBLE:
    case ACT_BEAVER:
        UserCommand("double");
        break;
    case ACT_TAKE:
        UserCommand("take");
        break;
    case ACT_PASS:
        UserCommand("drop");
        break;
    case ACT_UNDO:
        GTKUndoUser();          /* all the moves or the last one, as set in Settings > Game */
        break;
    case ACT_REROLL:
        UserCommand("reroll");
        break;
    case ACT_CONFIRM:
        UserCommand("confirmroll");
        break;
    }
}

/* the two buttons above the board in the analysis layout */
static void
board_topbar_analyze_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    /* analyses the whole match with the level of Settings > Analysis, then opens the review window */
    GTKAnalyzeMatchOnly();
    GTKNavigate(1);
}

static void
board_topbar_review_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKNavigate(1);
}

/* c: what the toolbar says is possible now (see ToolbarUpdate) */
static void
board_update_actions(BoardData * bd, toolbarcontrol c)
{
    gboolean fRoll = FALSE, fAnswer = FALSE, fBeaver = FALSE, fRerollChoice = FALSE;

    if (ed.active) {
        /* a position is being edited: no game buttons on the board */
    } else if (GTKInReviewMode()) {
        /* analysis layout (match over, file opened): nothing to roll or double, no buttons on the board
         * (Analyze and Game Review are real buttons above the board, see bd->topbar) */
    } else if (RerollPending() && bd->playing && !ToolbarIsEditing(pwToolbar)) {
        /* Re-roll mode: the player has rolled and chooses Re-roll (left) or Confirm (right) */
        fRerollChoice = TRUE;
    } else if (c == C_ROLLDOUBLE && !fAutoRoll && CubeActionPossible()) {
        /* when the player cannot double (or Auto Roll is on) the dice are rolled automatically */
        fRoll = TRUE;
    } else if (c == C_TAKEDROP) {
        /* only cube offers are answered: resignations are never offered (they are final at once) */
        fAnswer = TRUE;
        fBeaver = (!ms.nMatchTo && nBeavers > 0 && ms.nCube < MAX_CUBE);
    }

    bd->actionShow[ACT_ROLL] = bd->actionShow[ACT_DOUBLE] = fRoll;
    bd->actionShow[ACT_TAKE] = bd->actionShow[ACT_PASS] = fAnswer;
    bd->actionShow[ACT_BEAVER] = fBeaver;
    bd->actionShow[ACT_REROLL] = bd->actionShow[ACT_CONFIRM] = fRerollChoice;
    /* (not while a position is being edited: the edit panel above the board has the buttons then) */
    if (bd->topbar && gtk_widget_get_visible(bd->topbar) != (GTKInReviewMode() != 0 && !ed.active)) {
        gtk_widget_set_visible(bd->topbar, GTKInReviewMode() != 0 && !ed.active);
        gtk_widget_queue_resize(bd->topbar);
    }
    board_action_hover(bd, -1, -1);     /* the buttons changed: no hover colour, normal pointer */
    /* the roll goes on the side of the player who rolls (where his dice appear); the answer is always in
     * the right half, because the offered cube is always shown in the left half (see CubePosition) */
    bd->actionRight = TRUE;     /* the dice always land in the right half now */
    if (bd->drawing_area)
        gtk_widget_queue_draw(bd->drawing_area);
}
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
/* The round pictures in the player cards: a bot has its portrait, the plain computer player the shark fin, a human the
 * initial letter in a Shark-blue circle.  Redone only when the player of a card changes. */
static void
board_update_pictures(BoardData * bd)
{
    const char *aszName[2] = { bd->name_opponent, bd->name };
    GtkWidget *apw[2] = { bd->pic0, bd->pic1 };
    int i, j;

    for (i = 0; i < 2; i++) {
        int kind = 0;
        gchar *szKey;

        if (!apw[i] || !aszName[i] || !*aszName[i])
            continue;
        for (j = 0; j < 2; j++)
            if (!strcmp(ap[j].szName, aszName[i])) {
                if (ap[j].pt == PLAYER_GNU)
                    kind = ap[j].pPersona ? 1 : 2;
                break;
            }
        szKey = g_strdup_printf("%d:%d:%s", kind, bd->picSize, aszName[i]);
        if (strcmp(szKey, bd->picKey[i])) {
            GdkPixbuf *pb = PlayerSquarePicture(aszName[i], kind, bd->picSize);
            GtkWidget *eb = gtk_widget_get_parent(apw[i]);

            if (pb) {
                gtk_image_set_from_pixbuf(GTK_IMAGE(apw[i]), pb);
                g_object_unref(pb);
            }
            /* only a human player can change his photo (click on it) */
            g_object_set_data(G_OBJECT(eb), "human", GINT_TO_POINTER(kind == 0));
            gtk_widget_set_tooltip_text(eb, kind == 0 ? _("Click to change your photo") : NULL);
            g_strlcpy(bd->picKey[i], szKey, sizeof bd->picKey[i]);
        }
        g_free(szKey);
    }
}

/* the picture size follows the height of the window: set in board_size_allocate, applied in an idle call (the
 * pictures must not be changed while the board is being allocated) */
static guint idPicSize = 0;

static GtkWidget *pwMatchFrame = NULL;  /* the match card */
/* the match card is 70 % as high as a player card (a player card = its picture + 78 px of name, score and borders) */
#define MATCH_CARD_HEIGHT(pic) (((pic) + 78) * 7 / 10)

static gboolean
board_pic_size_idle(gpointer p)
{
    idPicSize = 0;
    board_update_pictures((BoardData *) p);
    if (pwMatchFrame)
        gtk_widget_set_size_request(pwMatchFrame, -1, MATCH_CARD_HEIGHT(((BoardData *) p)->picSize));
    return FALSE;
}

/* a human player clicks his picture: choose a photo, or remove it */
static void
board_photo_choose(GtkMenuItem * UNUSED(mi), gpointer data)
{
    BoardData *bd = g_object_get_data(G_OBJECT(data), "bd");
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(data), "index"));
    const char *szName = i == 0 ? bd->name_opponent : bd->name;
    GtkWidget *dlg = gtk_file_chooser_dialog_new(_("Choose your photo"), GTK_WINDOW(pwMain),
                                                 GTK_FILE_CHOOSER_ACTION_OPEN,
                                                 _("Cancel"), GTK_RESPONSE_CANCEL, _("Open"), GTK_RESPONSE_ACCEPT,
                                                 NULL);
    GtkFileFilter *flt = gtk_file_filter_new();

    gtk_file_filter_set_name(flt, _("Pictures"));
    gtk_file_filter_add_pixbuf_formats(flt);
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(dlg), flt);

    if (gtk_dialog_run(GTK_DIALOG(dlg)) == GTK_RESPONSE_ACCEPT) {
        gchar *fn = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(dlg));
        GdkPixbuf *src = fn ? gdk_pixbuf_new_from_file(fn, NULL) : NULL;

        if (src) {
            int w = gdk_pixbuf_get_width(src), h = gdk_pixbuf_get_height(src), s = MIN(w, h);
            GdkPixbuf *sq = gdk_pixbuf_new_subpixbuf(src, (w - s) / 2, (h - s) / 2, s, s);
            GdkPixbuf *small = gdk_pixbuf_scale_simple(sq, 256, 256, GDK_INTERP_BILINEAR);
            gchar *path = PlayerPhotoPath(szName), *dir = g_path_get_dirname(path);

            g_mkdir_with_parents(dir, 0700);
            gdk_pixbuf_save(small, path, "png", NULL, NULL);
            g_free(dir);
            g_free(path);
            g_object_unref(small);
            g_object_unref(sq);
            g_object_unref(src);
        } else {
            GtkWidget *err = gtk_message_dialog_new(GTK_WINDOW(pwMain), GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
                                                    GTK_BUTTONS_OK, "%s", _("That file is not a picture."));

            gtk_dialog_run(GTK_DIALOG(err));
            gtk_widget_destroy(err);
        }
        g_free(fn);
        bd->picKey[i][0] = 0;
        board_update_pictures(bd);
    }
    gtk_widget_destroy(dlg);
}

static void
board_photo_remove(GtkMenuItem * UNUSED(mi), gpointer data)
{
    BoardData *bd = g_object_get_data(G_OBJECT(data), "bd");
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(data), "index"));
    gchar *path = PlayerPhotoPath(i == 0 ? bd->name_opponent : bd->name);

    g_unlink(path);
    g_free(path);
    bd->picKey[i][0] = 0;
    board_update_pictures(bd);
}

static gboolean
board_photo_press(GtkWidget * eb, GdkEventButton * UNUSED(event), gpointer UNUSED(p))
{
    BoardData *bd = g_object_get_data(G_OBJECT(eb), "bd");
    int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(eb), "index"));
    GtkWidget *menu, *item;
    gchar *path;
    gboolean fHave;

    if (!GPOINTER_TO_INT(g_object_get_data(G_OBJECT(eb), "human")))
        return FALSE;

    path = PlayerPhotoPath(i == 0 ? bd->name_opponent : bd->name);
    fHave = g_file_test(path, G_FILE_TEST_EXISTS);
    g_free(path);

    menu = gtk_menu_new();
    item = gtk_menu_item_new_with_label(_("Choose photo..."));
    g_signal_connect(item, "activate", G_CALLBACK(board_photo_choose), eb);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    if (fHave) {
        item = gtk_menu_item_new_with_label(_("Remove photo"));
        g_signal_connect(item, "activate", G_CALLBACK(board_photo_remove), eb);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    }
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_widget(GTK_MENU(menu), eb, GDK_GRAVITY_CENTER, GDK_GRAVITY_NORTH, NULL);   /* over the picture */
    return TRUE;
}

static gboolean
board_photo_crossing(GtkWidget * eb, GdkEventCrossing * event, gpointer UNUSED(p))
{
    GdkWindow *win = gtk_widget_get_window(eb);

    if (win) {
        GdkCursor *cur = NULL;

        if (event->type == GDK_ENTER_NOTIFY && GPOINTER_TO_INT(g_object_get_data(G_OBJECT(eb), "human")))
            cur = gdk_cursor_new_from_name(gtk_widget_get_display(eb), "pointer");
        gdk_window_set_cursor(win, cur);
        if (cur)
            g_object_unref(cur);
    }
    return FALSE;
}

/* the picture of a player card: an image in an event box (a click on it changes the photo of a human) */
static GtkWidget *
board_photo_box(BoardData * bd, GtkWidget * image, int index)
{
    GtkWidget *eb = gtk_event_box_new();

    gtk_widget_set_margin_start(eb, 6);
    gtk_widget_set_margin_end(eb, 6);
    gtk_widget_set_margin_top(eb, 6);
    gtk_widget_set_margin_bottom(eb, 4);
    gtk_container_add(GTK_CONTAINER(eb), image);
    gtk_widget_add_events(eb, GDK_BUTTON_PRESS_MASK | GDK_ENTER_NOTIFY_MASK | GDK_LEAVE_NOTIFY_MASK);
    g_object_set_data(G_OBJECT(eb), "bd", bd);
    g_object_set_data(G_OBJECT(eb), "index", GINT_TO_POINTER(index));
    g_signal_connect(eb, "button-press-event", G_CALLBACK(board_photo_press), NULL);
    g_signal_connect(eb, "enter-notify-event", G_CALLBACK(board_photo_crossing), NULL);
    g_signal_connect(eb, "leave-notify-event", G_CALLBACK(board_photo_crossing), NULL);
    return eb;
}
#endif
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
/* The pip counts (or EPC) are drawn on the bar: the top player's at the top end, the bottom player's at
 * the bottom end (new interface; the player cards no longer show them). */
static void
board_draw_barpips(cairo_t * cr, BoardData * bd, int height)
{
    int j, ns = bd->rd->nSize;
    double cx = BOARD_WIDTH * ns / 2.0;
    int fontpx = MAX(14, (int) (2.8 * ns));
    PangoFontDescription *dmain;
    PangoLayout *lmain;

    if (!bd->barPip[0][0] && !bd->barPip[1][0])
        return;

    dmain = pango_font_description_from_string("Sans");
    pango_font_description_set_absolute_size(dmain, fontpx * PANGO_SCALE);
    lmain = pango_cairo_create_layout(cr);
    pango_layout_set_font_description(lmain, dmain);

    /* plain white number, no backing and no difference (barDiff is kept for a possible later use) */
    for (j = 0; j < 2; j++) {
        int tw1, th1;
        double by;

        if (!bd->barPip[j][0])
            continue;
        pango_layout_set_text(lmain, bd->barPip[j], -1);
        pango_layout_get_pixel_size(lmain, &tw1, &th1);
        by = (j == 0) ? (BORDER_HEIGHT + 2) * ns : height - (BORDER_HEIGHT + 2) * ns - th1;

        cairo_save(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_move_to(cr, cx - tw1 / 2.0, by);
        pango_cairo_show_layout(cr, lmain);
        cairo_restore(cr);
    }
    g_object_unref(lmain);
    pango_font_description_free(dmain);
}

/* Re-roll mode: the re-rolls each player has left in this game, as three small dots on the bar next to his pip count
 * (filled = left, ring = used): the top player's under his number at the top end, the bottom player's above his number
 * at the bottom end. */
static void
board_draw_rerolls(cairo_t * cr, BoardData * bd, int height)
{
    int j, ns = bd->rd->nSize;
    double cx = BOARD_WIDTH * ns / 2.0;
    double r = MAX(2.5, 0.75 * ns), step = 3.2 * r;
    int fontpx = MAX(14, (int) (2.8 * ns));

    if (!fReroll || ms.gs != GAME_PLAYING || !bd->playing)
        return;

    for (j = 0; j < 2; j++) {
        /* by player INDEX, not by name (two players may have the same name): the board always shows ap[0] at the top
         * and ap[1] at the bottom (see game_set() callers in gnubg.c / show.c) */
        int iPlayer = j, nLeft, d;
        double cy;

        nLeft = RerollsLeft(iPlayer);
        cy = (j == 0) ? (BORDER_HEIGHT + 2) * ns + fontpx * 1.6 + r
            : height - (BORDER_HEIGHT + 2) * ns - fontpx * 1.6 - r;

        cairo_save(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_set_line_width(cr, 1.3);
        for (d = 0; d < REROLLS_PER_GAME; d++) {
            double x = cx + (d - (REROLLS_PER_GAME - 1) / 2.0) * step;

            cairo_new_sub_path(cr);
            cairo_arc(cr, x, cy, r, 0, 2 * G_PI);
            if (d < nLeft)
                cairo_fill(cr);
            else
                cairo_stroke(cr);
        }
        cairo_restore(cr);
    }
}
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
/* Which of the two dice on the board have been played so far (used[i]): from the pips the player has moved since
 * the dice were rolled.  A double has two dice shown for four moves: the first fades after two moves, the second
 * after four.  A bear-off with a bigger die than needed counts as that bigger die. */
static void
board_dice_used(BoardData * bd, int used[2])
{
    TanBoard now;
    unsigned int pn[2], po[2];
    int d1 = (int) bd->diceRoll[0], d2 = (int) bd->diceRoll[1], diff, cMax, cOff;

    used[0] = used[1] = 0;
    if (!bd->playing || bd->diceShown != DICE_ON_BOARD || ToolbarIsEditing(pwToolbar) || d1 < 1 || d1 > 6 || d2 < 1
        || d2 > 6 || ms.fTurn < 0 || ap[ms.fTurn].pt != PLAYER_HUMAN)
        return;
    read_board(bd, now);
    PipCount((ConstTanBoard) bd->old_board, po);
    PipCount((ConstTanBoard) now, pn);
    diff = MAX((int) po[0] - (int) pn[0], (int) po[1] - (int) pn[1]);   /* what the player on roll has moved */
    {                           /* checkers borne off since the roll: the pips alone cannot tell one big-die bear-off
                                 * from two small ones (4-1, two checkers on the 1-point: diff 2) */
        int s, i, nOld[2] = { 0, 0 }, nNow[2] = { 0, 0 };

        for (s = 0; s < 2; s++)
            for (i = 0; i < 25; i++) {
                nOld[s] += (int) bd->old_board[s][i];
                nNow[s] += (int) now[s][i];
            }
        cOff = MAX(nOld[0] - nNow[0], nOld[1] - nNow[1]);
        if (cOff < 0)
            cOff = 0;
    }

    /* How many chequer moves the rules allow with this roll (cMax): a die that cannot be played at all (6-3 when
     * only the 3 can be played), or cannot be played any more, is drawn faded from the start, like a played one. */
    cMax = (d1 == d2) ? 4 : 2;
    if (bd->all_moves && bd->move_list.amMoves)
        cMax = (int) bd->move_list.cMaxMoves;
    if (cMax > 4)
        cMax = 4;

    if (d1 == d2) {
        int n = diff > 0 ? diff / d1 : 0;

        if (diff > 0 && n == 0)
            n = 1;              /* a bear-off with a smaller distance */
        if (cOff > n)
            n = cOff;           /* each checker borne off is at least one move */
        used[0] = n >= MIN(2, cMax);    /* the first die stands for moves 1 and 2, the second for moves 3 and 4 */
        used[1] = cMax <= 2 || n >= cMax;
        return;
    }
    if (cMax == 0) {            /* no legal move at all */
        used[0] = used[1] = 1;
        return;
    }
    if (cMax == 1) {            /* only one of the two dice can be played */
        if (diff > 0) {         /* ... and it has been played */
            used[0] = used[1] = 1;
        } else if (bd->all_moves && bd->move_list.amMoves) {
            int usable[2] = { 0, 0 };
            unsigned int m;

            for (m = 0; m < bd->move_list.cMoves; m++) {
                const int *pm = bd->move_list.amMoves[m].anMove;
                int pips = pm[0] - pm[1];

                if (bd->move_list.amMoves[m].cMoves != 1 || pm[0] < 0 || pips != (int) bd->move_list.cMaxPips)
                    continue;   /* not a single move, or not the one the rules ask for (the bigger die first) */
                usable[0] |= (pips == d1 || (pm[1] < 0 && pips < d1));
                usable[1] |= (pips == d2 || (pm[1] < 0 && pips < d2));
            }
            if (usable[0] != usable[1])
                used[usable[0] ? 1 : 0] = 1;
        }
        return;
    }
    if (diff <= 0)
        return;
    if (diff >= d1 + d2 || cOff >= 2) {
        used[0] = used[1] = 1;
    } else if (diff == d1) {
        used[0] = 1;
    } else if (diff == d2) {
        used[1] = 1;
    } else {                    /* bear-off: the die that is big enough */
        int small = MIN(d1, d2), iSmall = d1 <= d2 ? 0 : 1;

        if (diff <= small)
            used[iSmall] = 1;   /* the smaller die is enough */
        else
            used[1 - iSmall] = 1;
    }
}

/* a die that has been played is drawn faded (a pale veil over it) */
static void
board_draw_dice_used(cairo_t * cr, BoardData * bd)
{
    int used[2], i, ns = bd->rd->nSize;

    board_dice_used(bd, used);
    for (i = 0; i < 2; i++) {
        double x, y, w, h, r;

        if (!used[i] || bd->x_dice[i] <= 0)
            continue;
        x = bd->x_dice[i] * ns;
        y = bd->y_dice[i] * ns;
        w = DIE_WIDTH * ns;
        h = DIE_HEIGHT * ns;
        r = MAX(3.0, 0.16 * w);
        cairo_save(cr);
        cairo_new_sub_path(cr);
        cairo_arc(cr, x + w - r, y + r, r, -G_PI / 2, 0);
        cairo_arc(cr, x + w - r, y + h - r, r, 0, G_PI / 2);
        cairo_arc(cr, x + r, y + h - r, r, G_PI / 2, G_PI);
        cairo_arc(cr, x + r, y + r, r, G_PI, 3 * G_PI / 2);
        cairo_close_path(cr);
        cairo_set_source_rgba(cr, 0.92, 0.92, 0.88, 0.62);
        cairo_fill(cr);
        cairo_restore(cr);
    }
}
#endif

#if GTK_CHECK_VERSION(3,0,0)
static gboolean
board_draw(GtkWidget *widget, cairo_t *cr, gpointer user_data)
{
    BoardData *bd = user_data;
    if (!bd || !bd->rd || bd->rd->nSize == 0)
        return TRUE;

    board_draw_area(cr, 0, 0, gtk_widget_get_allocated_width(widget),
                    gtk_widget_get_allocated_height(widget), bd);
#if !GTK_CHECK_VERSION(4,0,0)
    board_draw_dice_used(cr, bd);
    board_draw_barpips(cr, bd, gtk_widget_get_allocated_height(widget));
    board_draw_rerolls(cr, bd, gtk_widget_get_allocated_height(widget));
    board_draw_actions(cr, bd, gtk_widget_get_allocated_height(widget));
#endif
    return TRUE;
}
#else
static gboolean
board_expose(GtkWidget * drawing_area, GdkEventExpose * event, BoardData * bd)
{
    int x, y, cx, cy;
    cairo_t *cr;

    g_assert(GTK_IS_DRAWING_AREA(drawing_area));

    if (bd->rd->nSize == 0)
        return TRUE;

    x = event->area.x;
    y = event->area.y;
    cx = event->area.width;
    cy = event->area.height;

    if (x < 0) {
        cx += x;
        x = 0;
    }

    if (y < 0) {
        cy += y;
        y = 0;
    }

    if (y + cy > BOARD_HEIGHT * (int) bd->rd->nSize)
        cy = BOARD_HEIGHT * bd->rd->nSize - y;

    if (x + cx > BOARD_WIDTH * (int) bd->rd->nSize)
        cx = BOARD_WIDTH * bd->rd->nSize - x;

    if (cx <= 0 || cy <= 0)
        return TRUE;

    cr = gdk_cairo_create(gtk_widget_get_window(drawing_area));
    board_draw_area(cr, x, y, cx, cy, bd);
    cairo_destroy(cr);

    return TRUE;
}
#endif

extern void
stop_board_expose(BoardData * bd)
{
#if GTK_CHECK_VERSION(3,0,0)
    g_signal_handlers_disconnect_by_func(G_OBJECT(bd->drawing_area), (gpointer) G_CALLBACK(board_draw), bd);
#else
    g_signal_handlers_disconnect_by_func(G_OBJECT(bd->drawing_area), (gpointer) G_CALLBACK(board_expose), bd);
#endif
}

static void
board_invalidate_rect(GtkWidget * drawing_area, int x, int y, int
                      cx, int cy, BoardData * UNUSED(bd))
{
    g_assert(GTK_IS_DRAWING_AREA(drawing_area));

    {
#if GTK_CHECK_VERSION(4,0,0)
        gtk_widget_queue_draw(drawing_area);
#else
        GdkRectangle r;

        r.x = x;
        r.y = y;
        r.width = cx;
        r.height = cy;

        if (gtk_widget_get_window(drawing_area))
            gdk_window_invalidate_rect(gtk_widget_get_window(drawing_area), &r, FALSE);
#endif
    }
}

static void
board_invalidate_point(BoardData * bd, int n)
{
    int x, y, cx, cy;

    if (bd->rd->nSize == 0)
        return;

    point_area(bd, n, &x, &y, &cx, &cy);

    board_invalidate_rect(bd->drawing_area, x, y, cx, cy, bd);
}

static void
board_invalidate_dice(BoardData * bd)
{
    int x, y, cx, cy;

    x = bd->x_dice[0] * bd->rd->nSize;
    y = bd->y_dice[0] * bd->rd->nSize;
    cx = DIE_WIDTH * bd->rd->nSize;
    cy = DIE_HEIGHT * bd->rd->nSize;

    board_invalidate_rect(bd->drawing_area, x, y, cx, cy, bd);

    x = bd->x_dice[1] * bd->rd->nSize;
    y = bd->y_dice[1] * bd->rd->nSize;

    board_invalidate_rect(bd->drawing_area, x, y, cx, cy, bd);
}

static void
board_invalidate_labels(BoardData * bd)
{
    int x, y, cx, cy;

    x = 0;
    y = 0;
    cx = BOARD_WIDTH * bd->rd->nSize;
    cy = BORDER_HEIGHT * bd->rd->nSize;

    board_invalidate_rect(bd->drawing_area, x, y, cx, cy, bd);

    x = 0;
    y = (BOARD_HEIGHT - BORDER_HEIGHT) * bd->rd->nSize;
    cx = BOARD_WIDTH * bd->rd->nSize;
    cy = BORDER_HEIGHT * bd->rd->nSize;

    board_invalidate_rect(bd->drawing_area, x, y, cx, cy, bd);
}

static void
board_invalidate_cube(BoardData * bd)
{
    int x, y, orient;

    CubePosition(bd->crawford_game, bd->cube_use, bd->doubled, bd->cube_owner, fClockwise, &x, &y, &orient);

    board_invalidate_rect(bd->drawing_area, x * bd->rd->nSize,
                          y * bd->rd->nSize, CUBE_WIDTH * bd->rd->nSize, CUBE_HEIGHT * bd->rd->nSize, bd);
}

static void
board_invalidate_resign(BoardData * bd)
{
    int x, y, orient;

    resign_position(bd, &x, &y, &orient);

    board_invalidate_rect(bd->drawing_area, x * bd->rd->nSize,
                          y * bd->rd->nSize, RESIGN_WIDTH * bd->rd->nSize, RESIGN_HEIGHT * bd->rd->nSize, bd);
}

static void
board_invalidate_arrow(BoardData * bd)
{
    int x, y;

    ArrowPosition(fClockwise, bd->turn, bd->rd->nSize, &x, &y);

    board_invalidate_rect(bd->drawing_area, x, y, ARROW_WIDTH * bd->rd->nSize, ARROW_HEIGHT * bd->rd->nSize, bd);
}

static int
board_point(GtkWidget * UNUSED(board), BoardData * bd, int x0, int y0)
{
    int i, x, y, cx, cy, xCube, yCube;

    x0 /= bd->rd->nSize;
    y0 /= bd->rd->nSize;

    if (intersects(x0, y0, 0, 0, bd->x_dice[0], bd->y_dice[0], DIE_WIDTH, DIE_HEIGHT) ||
        intersects(x0, y0, 0, 0, bd->x_dice[1], bd->y_dice[1], DIE_WIDTH, DIE_HEIGHT))
        return POINT_DICE;

    CubePosition(bd->crawford_game, bd->cube_use, bd->doubled, bd->cube_owner, fClockwise, &xCube, &yCube, NULL);
    if (intersects(x0, y0, 0, 0, xCube, yCube, CUBE_WIDTH, CUBE_HEIGHT))
        return POINT_CUBE;

    resign_position(bd, &xCube, &yCube, NULL);
    if (intersects(x0, y0, 0, 0, xCube, yCube, CUBE_WIDTH, CUBE_HEIGHT))
        return POINT_RESIGN;

    /* jsc: support for faster rolling of dice by clicking board
     *
     * These arguments should be dynamically calculated instead
     * of hardcoded, but it's too painful right now.
     */
    if (intersects(x0, y0, 0, 0,
                   (BOARD_WIDTH + BAR_WIDTH) / 2, BORDER_HEIGHT + 5 * CHEQUER_HEIGHT,
                   6 * CHEQUER_WIDTH, BOARD_HEIGHT - 10 * CHEQUER_HEIGHT - BORDER_HEIGHT * 3))
        return POINT_RIGHT;
    else if (intersects(x0, y0, 0, 0,
                        BEAROFF_WIDTH, BORDER_HEIGHT + 5 * CHEQUER_HEIGHT,
                        6 * CHEQUER_WIDTH, BOARD_HEIGHT - 10 * CHEQUER_HEIGHT - BORDER_HEIGHT * 3))
        return POINT_LEFT;

    for (i = 0; i < 28; i++) {
        point_area(bd, i, &x, &y, &cx, &cy);

        x /= bd->rd->nSize;
        y /= bd->rd->nSize;
        cx /= bd->rd->nSize;
        cy /= bd->rd->nSize;

        if (intersects(x0, y0, 0, 0, x, y, cx, cy))
            return i;
    }

    return -1;
}

static void
update_gnubg_id(BoardData * bd, const TanBoard points)
{
    int anScore[2];
    int fCubeOwner;
    gchar *str;

    anScore[0] = bd->score_opponent;
    anScore[1] = bd->score;

    if (bd->can_double) {
        if (bd->opponent_can_double)
            fCubeOwner = -1;
        else
            fCubeOwner = 1;
    } else {
        fCubeOwner = 0;
    }
    str = g_strdup_printf("%s:%s",
                          PositionID(points),
                          MatchID(bd->diceRoll, ms.fTurn, ms.fResigned,
                                  ms.fDoubled, ms.fMove, fCubeOwner, bd->crawford_game, bd->match_to,
                                  anScore, bd->cube, ms.fJacoby, ms.gs));

    gtk_label_set_text(GTK_LABEL(pwGnubgID), str);
    g_free(str);
}

extern char *
ReturnHits(TanBoard anBoard)
{
    int aiHit[15];
    int i, j, k, l, m, n, c;
    movelist ml;
    int aiDiceHit[6][6];

    memset(aiHit, 0, sizeof(aiHit));
    memset(aiDiceHit, 0, sizeof(aiDiceHit));

    SwapSides(anBoard);

    /* find blots */

    for (i = 0; i < 6; ++i)
        for (j = 0; j <= i; ++j) {

            if (!(c = GenerateMoves(&ml, (ConstTanBoard) anBoard, i + 1, j + 1, FALSE)))
                /* no legal moves */
                continue;

            k = 0;
            for (l = 0; l < 24; ++l)
                if (anBoard[0][l] == 1) {
                    for (m = 0; m < c; ++m) {
                        move *pm = &ml.amMoves[m];
                        for (n = 0; n < 4 && pm->anMove[2 * n] > -1; ++n)
                            if (pm->anMove[2 * n + 1] == (23 - l)) {
                                /* hit */
                                aiHit[k] += 2 - (i == j);
                                ++aiDiceHit[i][j];
                                /* next point */
                                goto nextpoint;
                            }
                    }
                  nextpoint:
                    ++k;
                }

        }

    for (j = 14; j >= 0; --j)
        if (aiHit[j])
            break;

    if (j >= 0) {
        char *pch = g_malloc(3 * (j + 1) + 200);
        strcpy(pch, "");
        for (i = 0; i <= j; ++i)
            if (aiHit[i])
                sprintf(strchr(pch, 0), "%d ", aiHit[i]);

        for (n = 0, i = 0; i < 6; ++i)
            for (j = 0; j <= i; ++j)
                n += (aiDiceHit[i][j] > 0) * (2 - (i == j));

        sprintf(strchr(pch, 0), ngettext("(no hit: %d roll)", "(no hit: %d rolls)", (36 - n)), 36 - n);
        return pch;
    }

    return NULL;
}

static void
show_pip_none(BoardData * UNUSED(bd), const TanBoard UNUSED(points), GString * gst[4])
{
    g_string_append_printf(gst[0], _("n/a"));
    g_string_append_printf(gst[1], _("n/a"));
    g_string_append_printf(gst[2], _("Pips: "));
    g_string_append_printf(gst[3], _("Pips: "));
}

static void
show_pip_pip(BoardData * bd, const TanBoard points, GString * gst[4])
{
    unsigned int anPip[2];
    int f;
    PipCount(points, anPip);
    f = (bd->turn > 0);
    g_string_append_printf(gst[0], "%u (%+d)", anPip[!f], (int) (anPip[!f] - anPip[f]));
    g_string_append_printf(gst[1], "%u (%+d)", anPip[f], (int) (anPip[f] - anPip[!f]));
    g_string_append_printf(gst[2], _("Pips: "));
    g_string_append_printf(gst[3], _("Pips: "));
}

static void
show_pip_epc(BoardData * bd, const TanBoard points, GString * gst[4])
{
    int f;
    float arEPC[2];
    if (EPC(points, arEPC, NULL, NULL, NULL, TRUE) != 0) {
        show_pip_pip(bd, points, gst);
        return;
    }
    f = (bd->turn > 0);
    g_string_append_printf(gst[0], "%.2f (%+.2f)", arEPC[!f], arEPC[!f] - arEPC[f]);
    g_string_append_printf(gst[1], "%.2f (%+.2f)", arEPC[f], arEPC[f] - arEPC[!f]);
    g_string_append_printf(gst[2], _("EPC: "));
    g_string_append_printf(gst[3], _("EPC: "));
}

static void
show_pip_pwe(BoardData * bd, const TanBoard points, GString * gst[4])
{
    unsigned int anPip[2];
    int f;
    float arEPC[2];
    if (EPC(points, arEPC, NULL, NULL, NULL, TRUE) != 0) {
        show_pip_pip(bd, points, gst);
        return;
    }
    PipCount(points, anPip);
    f = (bd->turn > 0);
    g_string_append_printf(gst[0], " %u + %.2f = %.2f(%+.2f)", anPip[!f],
                           arEPC[!f] - (float) anPip[!f], arEPC[!f], arEPC[!f] - arEPC[f]);
    g_string_append_printf(gst[1], " %u + %.2f = %.2f(%+.2f)", anPip[f],
                           arEPC[f] - (float) anPip[f], arEPC[f], arEPC[f] - arEPC[!f]);
    g_string_append_printf(gst[2], _("EPC: "));
    g_string_append_printf(gst[3], _("EPC: "));
}

extern void
update_pipcount(BoardData * bd, const TanBoard points)
{
    int i;
    GString *gst[4];

    for (i = 0; i < 4; i++)
        gst[i] = g_string_new(NULL);

    switch (gui_show_pips) {
    case GUI_SHOW_PIPS_WASTAGE:
        show_pip_pwe(bd, points, gst);
        break;
    case GUI_SHOW_PIPS_EPC:
        show_pip_epc(bd, points, gst);
        break;
    case GUI_SHOW_PIPS_PIPS:
        show_pip_pip(bd, points, gst);
        break;
    default:
        show_pip_none(bd, points, gst);
    }

    /* the same numbers, short, for the bar: number and difference to the other player */
    {
        unsigned int anPip[2];
        float arEPC[2];
        int f = (bd->turn > 0), j;
        gboolean fEPC = (gui_show_pips == GUI_SHOW_PIPS_EPC || gui_show_pips == GUI_SHOW_PIPS_WASTAGE) &&
            EPC(points, arEPC, NULL, NULL, NULL, TRUE) == 0;

        bd->barPip[0][0] = bd->barPip[1][0] = bd->barDiff[0][0] = bd->barDiff[1][0] = 0;
        if (gui_show_pips != GUI_SHOW_PIPS_NONE) {
            PipCount(points, anPip);
            for (j = 0; j < 2; j++) {
                int mine = j == 0 ? !f : f;    /* same assignment as the card labels */

                if (fEPC) {
                    g_snprintf(bd->barPip[j], sizeof bd->barPip[j], "%.1f", arEPC[mine]);
                    g_snprintf(bd->barDiff[j], sizeof bd->barDiff[j], "%+.1f", arEPC[mine] - arEPC[!mine]);
                } else {
                    g_snprintf(bd->barPip[j], sizeof bd->barPip[j], "%u", anPip[mine]);
                    g_snprintf(bd->barDiff[j], sizeof bd->barDiff[j], "%+d", (int) (anPip[mine] - anPip[!mine]));
                }
            }
        }
        if (bd->drawing_area)
            gtk_widget_queue_draw(bd->drawing_area);
    }

    gtk_label_set_text(GTK_LABEL(bd->pipcount0), gst[0]->str);
    gtk_label_set_text(GTK_LABEL(bd->pipcount1), gst[1]->str);
    gtk_label_set_text(GTK_LABEL(bd->pipcountlabel0), gst[2]->str);
    gtk_label_set_text(GTK_LABEL(bd->pipcountlabel1), gst[3]->str);

    for (i = 0; i < 4; i++)
        g_string_free(gst[i], TRUE);

    UpdateTheoryData(bd, TT_PIPCOUNT | TT_EPC | TT_KLEINCOUNT, points);
}

int fGUIAutoConfirm = FALSE;    /* (set gui autoconfirm) a complete move is played without clicking the dice */

static void Confirm(BoardData * bd);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
static guint idAutoConfirm = 0;

static gboolean
AutoConfirmTimeout(gpointer p)
{
    BoardData *bd = p;

    idAutoConfirm = 0;
    /* only if the move is still complete and nothing is being dragged */
    if (fGUIAutoConfirm && bd->playing && bd->drag_point < 0 && bd->valid_move
        && bd->valid_move->cMoves == bd->move_list.cMaxMoves && bd->valid_move->cPips == bd->move_list.cMaxPips
        && bd->diceShown == DICE_ON_BOARD && ap[ms.fTurn].pt == PLAYER_HUMAN && !ToolbarIsEditing(pwToolbar))
        Confirm(bd);
    return FALSE;
}

static void
AutoConfirmSchedule(BoardData * bd)
{
    if (idAutoConfirm)
        g_source_remove(idAutoConfirm);
    idAutoConfirm = g_timeout_add(450, AutoConfirmTimeout, bd);
}
#endif

static int update_move(BoardData * bd);

/* Remember the board as it was before a checker move, so Undo can take just that move back.  Nothing is kept when the
 * board did not change. */
static void
board_undo_push(BoardData * bd, const int *before)
{
    if (memcmp(before, bd->points, sizeof bd->points) == 0)
        return;
    if (bd->nUndo >= (gint) G_N_ELEMENTS(bd->undoStack)) {
        memmove(bd->undoStack[0], bd->undoStack[1], sizeof bd->undoStack[0] * (bd->nUndo - 1));
        bd->nUndo--;
    }
    memcpy(bd->undoStack[bd->nUndo++], before, sizeof bd->points);
    gtk_widget_queue_draw(bd->drawing_area);    /* the Undo button on the board */
}

/* Undo, one checker move at a time: the board goes back to how it was before the last checker move of the move
 * being made. FALSE when there is none. */
extern gboolean
board_undo_step(BoardData * bd)
{
    if (bd->nUndo <= 0)
        return FALSE;
    bd->nUndo--;
    memcpy(bd->points, bd->undoStack[bd->nUndo], sizeof bd->points);
    update_move(bd);
    gtk_widget_queue_draw(bd->drawing_area);
    return TRUE;
}

/* A chequer has been moved or the board has been updated -- update the
 * move and position ID labels. */
static int
update_move(BoardData * bd)
{
    char *move = _("Illegal move"), move_buf[FORMATEDMOVESIZE];
    unsigned int i;
    TanBoard points;
    positionkey key;
    int fIncomplete = TRUE, fIllegal = TRUE;

    read_board(bd, points);
    update_gnubg_id(bd, (ConstTanBoard) points);
    update_pipcount(bd, (ConstTanBoard) points);

    bd->valid_move = NULL;

    if (ToolbarIsEditing(pwToolbar) && bd->playing) {
        move = _("(Editing)");
        fIncomplete = fIllegal = FALSE;
    } else if (EqualBoards((ConstTanBoard) points, (ConstTanBoard) bd->old_board)) {
        /* no move has been made */
        move = NULL;
        fIncomplete = fIllegal = FALSE;
    } else {
        PositionKey((ConstTanBoard) points, &key);

        for (i = 0; i < bd->move_list.cMoves; i++)
            if (EqualKeys(bd->move_list.amMoves[i].key, key)) {
                bd->valid_move = bd->move_list.amMoves + i;
                fIncomplete = bd->valid_move->cMoves < bd->move_list.cMaxMoves
                    || bd->valid_move->cPips < bd->move_list.cMaxPips;
                fIllegal = FALSE;
                FormatMove(move_buf, (ConstTanBoard) bd->old_board, bd->valid_move->anMove);
                move = move_buf;
                break;
            }

        if (bd->valid_move) {
            TanBoard anBoard;
            char *pch;
            PositionFromKey(anBoard, &bd->valid_move->key);
            if ((pch = ReturnHits(anBoard))) {
                outputf(_("Return hits: %s\n"), pch);
                outputx();
                g_free(pch);
            } else {
                outputl("");
                outputx();
            }

        }

    }

    /* show number of return hits */
    UpdateTheoryData(bd, TT_RETURNHITS, (ConstTanBoard) points);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_state_flags(bd->wmove, fIncomplete ? GTK_STATE_FLAG_ACTIVE : GTK_STATE_FLAG_NORMAL, TRUE);
#else
    gtk_widget_set_state(bd->wmove, fIncomplete ? GTK_STATE_ACTIVE : GTK_STATE_NORMAL);
#endif
    gtk_label_set_text(GTK_LABEL(bd->wmove), move);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* quick setting "play without clicking the dice": a complete legal move is played after a short pause */
    if (fGUIAutoConfirm && bd->valid_move && !fIncomplete && !fIllegal && bd->playing
        && !ToolbarIsEditing(pwToolbar) && ap[ms.fTurn].pt == PLAYER_HUMAN)
        AutoConfirmSchedule(bd);
    board_invalidate_dice(bd);  /* a played die is drawn faded: redraw the dice */
#endif

    return (fIllegal && !fGUIIllegal) ? -1 : 0;
}

static void
Confirm(BoardData * bd)
{

    char move[FORMATEDMOVESIZE];
    TanBoard points;

    read_board(bd, points);

    if (!bd->move_list.cMoves && EqualBoards((ConstTanBoard) points, (ConstTanBoard) bd->old_board))
        UserCommand("move");
    else if (bd->valid_move &&
             bd->valid_move->cMoves == bd->move_list.cMaxMoves && bd->valid_move->cPips == bd->move_list.cMaxPips) {
        FormatMovePlain(move, (ConstTanBoard)bd->old_board, bd->valid_move->anMove);

        UserCommand(move);
    } else
        /* Illegal move */
        board_beep(bd);
}

static void
board_start_drag(GtkWidget * UNUSED(widget), BoardData * bd, int
                 drag_point, int x, int y)
{

    bd->drag_point = drag_point;
    bd->drag_colour = bd->points[drag_point] < 0 ? -1 : 1;

    memcpy(bd->preDrag, bd->points, sizeof bd->preDrag);        /* for the one-move-at-a-time Undo */
    bd->points[drag_point] -= bd->drag_colour;

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        SetMovingPieceRotation(bd, bd->bd3d, bd->drag_point);
        updatePieceOccPos(bd, bd->bd3d);
    } else
#endif
    {
        board_invalidate_point(bd, drag_point);

#if !GTK_CHECK_VERSION(3,22,0)
        gdk_window_process_updates(gtk_widget_get_window(bd->drawing_area), FALSE);
#endif

        bd->x_drag = x;
        bd->y_drag = y;
    }
}

/*! \brief generates a list of legal (sub)moves
 * \param dice the dice
 * \param real_board the board being dragged from
 * \param old_board the board before the move
 * \param pml the output list of moves
 */
static void
generate_drag_moves(guint * dice, TanBoard real_board, TanBoard old_board, movelist * pml)
{
    if (dice[0] != dice[1]
        && memcmp(real_board, old_board, sizeof(TanBoard)) != 0) {
        /* only complete moves to disallow moving, e.g., a 2 twice in a
         * 42 roll */
        GenerateMoves(pml, (ConstTanBoard) old_board, dice[0], dice[1], FALSE);
    } else {
        /* complete and partial moves */
        GenerateMoves(pml, (ConstTanBoard) old_board, dice[0], dice[1], TRUE);
    }
}

/*! \brief the possible legal permutation of dice
 * \param dice the dice
 * \param perm the output permutations
 */
static void
setup_dice_perm(const guint * const dice, gint perm[][5])
{
    /* long but simple */
    if (dice[0] == dice[1]) {
        perm[0][0] = dice[0];
        perm[0][1] = -1;

        perm[1][0] = dice[0];
        perm[1][1] = dice[0];
        perm[1][2] = -1;

        perm[2][0] = dice[0];
        perm[2][1] = dice[0];
        perm[2][2] = dice[0];
        perm[2][3] = -1;

        perm[3][0] = dice[0];
        perm[3][1] = dice[0];
        perm[3][2] = dice[0];
        perm[3][3] = dice[0];
        perm[3][4] = -1;
    } else {
        perm[0][0] = dice[0];
        perm[0][1] = -1;

        perm[1][0] = dice[1];
        perm[1][1] = -1;

        perm[2][0] = dice[0];
        perm[2][1] = dice[1];
        perm[2][2] = -1;

        perm[3][0] = dice[1];
        perm[3][1] = dice[0];
        perm[3][2] = -1;
    }
}

/*! \brief apply a dice permutation to the board
 * \param board the real board
 * \param from_point the drag point in, the dest point out
 * \param permi the dice permutation
 * \return 1 if the move is legal, 0 otherwise
 */
static int
apply_perm(TanBoard board, int *from_point, int permi[])
{
    int j;
    for (j = 0; permi[j] > 0; j++) {
        if (ApplySubMove(board, *from_point, permi[j], TRUE) != 0)
            return 0;
        *from_point = MAX(-1, *from_point - permi[j]);
    }
    return 1;
}

/*! \brief finds legal destinations for a dragged chequer
 * \param bd The board with a chequer lifted
 * \param dest_points the legal destinations if any
 * \return TRUE when legal destinations are found
 */
static gboolean
legal_dest_points(BoardData * bd, int dest_points[4])
{

    unsigned int i;
    movelist ml;
    int count = 0;
    TanBoard real_board;
    int player = bd->drag_colour == -1 ? 0 : 1;
    int drag_point;
    gint perm[4][5];

    /* initialise */
    for (i = 0; i < 4; i++)
        dest_points[i] = -1;

    g_return_val_if_fail(ap[player].pt == PLAYER_HUMAN, FALSE);

    drag_point = player ? bd->drag_point - 1 : 24 - bd->drag_point;

    /* the current board including the dragged chequer */
    read_board(bd, real_board);
    real_board[1][drag_point]++;

    generate_drag_moves(bd->diceRoll, real_board, bd->old_board, &ml);
    setup_dice_perm(bd->diceRoll, perm);

    for (i = 0; i < 4; i++) {
        TanBoard board;
        int from_point = drag_point;
        memcpy(board, real_board, sizeof(TanBoard));
        if (!apply_perm(board, &from_point, perm[i]))
            continue;
        if (!board_in_list(&ml, (ConstTanBoard) bd->old_board, (ConstTanBoard) board, NULL))
            continue;

        /* from_point is now the final dest */
        if (from_point == -1) {
            /* bearoff */
            dest_points[count++] = player ? 26 : 27;
        } else {
            dest_points[count++] = player ? from_point + 1 : 24 - from_point;
        }

    }
    return count ? TRUE : FALSE;
}

#if defined(USE_BOARD3D)
static void
board_drag(GtkWidget * widget, BoardData * bd, int x, int y)
#else
static void
board_drag(GtkWidget * UNUSED(widget), BoardData * bd, int x, int y)
#endif
{
    g_assert(bd != NULL);
    g_assert(bd->drawing_area != NULL);

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        if (MouseMove3d(bd, bd->bd3d, bd->rd, x, y))
            gtk_widget_queue_draw(widget);
        return;
    }
#endif

    int chequer_w = CHEQUER_WIDTH * bd->rd->nSize;
    int chequer_h = CHEQUER_HEIGHT * bd->rd->nSize;
    int old_x = bd->x_drag;
    int old_y = bd->y_drag;

#if GTK_CHECK_VERSION(4,0,0)
    gtk_widget_queue_draw(bd->drawing_area);
#else
    // Invalidate (redraw) the old chequer area if it's valid
    if (old_x >= 0 && old_y >= 0) {
        gtk_widget_queue_draw_area(bd->drawing_area,
            old_x - chequer_w/2, old_y - chequer_h/2, chequer_w, chequer_h);
    }

    // Invalidate the new chequer area
    gtk_widget_queue_draw_area(bd->drawing_area,
        x - chequer_w/2, y - chequer_h/2, chequer_w, chequer_h);
#endif

    // Update drag position
    bd->x_drag = x;
    bd->y_drag = y;
}

static void
board_end_drag(GtkWidget * UNUSED(widget), BoardData * bd)
{
#if GTK_CHECK_VERSION(3,0,0)
    if (!bd || !bd->drawing_area)
        return;

    if (bd->rd->nSize == 0)
        return;

    gtk_widget_queue_draw(bd->drawing_area);
#else
    cairo_t *cr;
    unsigned char *puch;
    int s = bd->rd->nSize;
    GdkWindow *window = gtk_widget_get_window(bd->drawing_area);

    gdk_window_process_updates(window, FALSE);

    if (s == 0)
        return;

    puch = g_alloca(6 * s * 6 * s * 3);

    RenderArea(bd, puch, bd->x_drag - 3 * s, bd->y_drag - 3 * s, 6 * s, 6 * s);

    cr = gdk_cairo_create(window);
    draw_rgb_image(cr, puch, bd->x_drag - 3 * s, bd->y_drag - 3 * s, 6 * s, 6 * s);
    cairo_destroy(cr);

    gtk_widget_queue_draw(bd->drawing_area);
    gdk_window_process_updates(window, FALSE);
#endif
}

/* This code is called on a button release event
 *
 * Since this code has side-effects, it should only be called from
 * button_release_event().  Mainly, it assumes that a checker
 * has been picked up.  If the move fails, that pickup will be reverted.
 */

static gboolean
place_chequer_or_revert(BoardData * bd, int dest)
{
    /* This procedure has grown more complicated than I like
     * We might want to discard most of it and use a calculated list
     * of valid destination points (since we have the code for that available
     *
     * Known problems:
     *
     * Not tested for "allow dragging to illegal points". Unlikely to work, might crash
     * It is not possible to drag checkers from the bearoff tray. This must be corrected in
     * the pick-up code - this proc should be ready for it.
     *
     * Nis Jorgensen, 2004-06-17
     */

    int hitCheckers[4] = { 0, 0, 0, 0 };
    int unhitCheckers[4] = { 0, 0, 0, 0 };
    int bar, hit = 0;
    gboolean placed = TRUE;
    int unhit = 0;
    int oldpoints[28];
    int passpoint;
    int source, dest2, i;
    int diceset = (bd->diceRoll[0] >= 1 && bd->diceRoll[0] <= 6 && bd->diceRoll[1] >= 1 && bd->diceRoll[1] <= 6);

    /* dest2 is the destination point used  for numerical calculations */
    dest2 = dest;

    source = bd->drag_point;


    /* This is the opponents bar point */
    bar = bd->drag_colour == bd->colour ? 25 - bd->bar : bd->bar;


    if (dest == -1 || (bd->drag_colour > 0 ? bd->points[dest] < -1 : bd->points[dest] > 1) || dest == bar || dest > 27) {
        placed = FALSE;
        dest = dest2 = source;
    } else if (dest >= 26) {
        /* bearing off */
        dest = bd->drag_colour > 0 ? 26 : 27;
        dest2 = bd->drag_colour > 0 ? 0 : 25;
    }


    /* Check for hits, undoing hits, including pick-and pass */


    if (((source - dest2) * bd->drag_colour > 0)        /*We are moving forward */
        ||ToolbarIsEditing(pwToolbar)) {        /* Or in edit mode */
        if (bd->points[dest] == -bd->drag_colour) {
            /* outputf ("Hitting on %d \n", dest); */
            hit++;
            hitCheckers[0] = dest;
            bd->points[dest] = 0;
            bd->points[bar] -= bd->drag_colour;
            board_invalidate_point(bd, bar);
        }

        if (diceset && (bd->diceRoll[0] == bd->diceRoll[1])) {
            for (i = 1; i <= 3; i++) {
                passpoint = source - i * bd->diceRoll[0] * bd->drag_colour;
                if ((dest2 - passpoint) * bd->drag_colour >= 0)
                    break;
                if (bd->points[passpoint] == -bd->drag_colour) {
                    hit++;
                    hitCheckers[i] = passpoint;
                    bd->points[passpoint] += bd->drag_colour;
                    bd->points[bar] -= bd->drag_colour;
                    board_invalidate_point(bd, bar);
                    board_invalidate_point(bd, passpoint);
                }
            }
        } else {
            if (diceset && (Abs(source - dest2) == bd->diceRoll[0] + bd->diceRoll[1] ||
                            (dest > 25 && Abs(source - dest2) > MAX(bd->diceRoll[0], bd->diceRoll[1]))
                ))
                for (i = 0; i < 2; i++) {
                    passpoint = source - bd->diceRoll[i] * bd->drag_colour;
                    if ((dest2 - passpoint) * bd->drag_colour >= 0)
                        continue;
                    if (bd->points[passpoint] == -bd->drag_colour) {
                        hit++;
                        hitCheckers[i + 1] = passpoint;
                        bd->points[passpoint] += bd->drag_colour;
                        bd->points[bar] -= bd->drag_colour;
                        board_invalidate_point(bd, bar);
                        board_invalidate_point(bd, passpoint);

                        break;
                    }
                }
        }
    } else if ((source - dest2) * bd->drag_colour < 0) {

        /*
         * Check for taking chequer off point where we hit
         */

        /* check if the opponent had a chequer on the drag point (source),
         * and that it's not pick'n'pass */

        write_points(oldpoints, bd->turn, bd->nchequers, bd->old_board);

        if (oldpoints[source] == -bd->drag_colour) {
            unhit++;
            unhitCheckers[0] = source;
            bd->points[bar] += bd->drag_colour;
            board_invalidate_point(bd, bar);
            bd->points[source] -= bd->drag_colour;
            board_invalidate_point(bd, source);
        }

        if (diceset && (bd->diceRoll[0] == bd->diceRoll[1])) {
            /* Doubles are tricky - we can have pick-and-passed with 2 chequers */
            for (i = 1; i <= 3; i++) {
                passpoint = source + i * bd->diceRoll[0] * bd->drag_colour;
                if ((dest2 - passpoint) * bd->drag_colour <= 0)
                    break;
                if ((oldpoints[passpoint] == -bd->drag_colour) &&       /*there was a blot */
                    (bd->points[passpoint] == 0) &&     /* We actually did p&p */
                    bd->points[source] == oldpoints[source]) {  /* We didn't p&p with a second checker */
                    unhit++;
                    unhitCheckers[i] = passpoint;
                    bd->points[bar] += bd->drag_colour;
                    bd->points[passpoint] -= bd->drag_colour;
                    board_invalidate_point(bd, bar);
                    board_invalidate_point(bd, passpoint);
                }
            }
        } else if (diceset) {
            for (i = 0; i < 2; i++) {
                passpoint = source + bd->diceRoll[i] * bd->drag_colour;
                if ((dest2 - passpoint) * bd->drag_colour <= 0)
                    continue;
                if ((oldpoints[passpoint] == -bd->drag_colour) && (bd->points[passpoint] == 0)) {
                    unhit++;
                    unhitCheckers[i + 1] = passpoint;
                    bd->points[bar] += bd->drag_colour;
                    board_invalidate_point(bd, bar);
                    bd->points[passpoint] -= bd->drag_colour;
                    board_invalidate_point(bd, passpoint);
                }
            }

        }

    }

    bd->points[dest] += bd->drag_colour;
    board_invalidate_point(bd, dest);


    if (source != dest) {
        if (update_move(bd)) {
            /* the move was illegal; undo it */
            bd->points[source] += bd->drag_colour;
            board_invalidate_point(bd, source);
            bd->points[dest] -= bd->drag_colour;
            board_invalidate_point(bd, dest);
            if (hit > 0) {
                bd->points[bar] += hit * bd->drag_colour;
                board_invalidate_point(bd, bar);
                for (i = 0; i < 4; i++)
                    if (hitCheckers[i] > 0) {
                        bd->points[hitCheckers[i]] = -bd->drag_colour;
                        board_invalidate_point(bd, hitCheckers[i]);
                    }
            }

            if (unhit > 0) {
                bd->points[bar] -= unhit * bd->drag_colour;
                board_invalidate_point(bd, bar);
                for (i = 0; i < 4; i++)
                    if (unhitCheckers[i] > 0) {
                        bd->points[unhitCheckers[i]] += bd->drag_colour;
                        board_invalidate_point(bd, unhitCheckers[i]);
                    }
            }

            update_move(bd);
            placed = FALSE;
        }
    }

    board_invalidate_point(bd, placed ? dest : source);

#if defined(USE_BOARD3D)
    if (placed && display_is_3d(bd->rd))
        PlaceMovingPieceRotation(bd, bd->bd3d, dest, source);
#endif
    return placed;
}

/* jsc: Special version :( of board_point which also allows clicking on a
 * small border and all bearoff trays */
static int
board_point_with_border(GtkWidget * UNUSED(board), BoardData * bd, int x0, int y0)
{
    int i, x, y, cx, cy, xCube, yCube;

    x0 /= bd->rd->nSize;
    y0 /= bd->rd->nSize;

    /* Similar to board_point, but adds the nasty y-=3 cy+=3 border
     * allowances */

    if (intersects(x0, y0, 0, 0, bd->x_dice[0], bd->y_dice[0], DIE_WIDTH, DIE_HEIGHT) ||
        intersects(x0, y0, 0, 0, bd->x_dice[1], bd->y_dice[1], DIE_WIDTH, DIE_HEIGHT))
        return POINT_DICE;

    CubePosition(bd->crawford_game, bd->cube_use, bd->doubled, bd->cube_owner, fClockwise, &xCube, &yCube, NULL);
    if (intersects(x0, y0, 0, 0, xCube, yCube, CUBE_WIDTH, CUBE_HEIGHT))
        return POINT_CUBE;

    if (intersects(x0, y0, 0, 0,
                   (BOARD_WIDTH + BAR_WIDTH) / 2, BORDER_HEIGHT + 5 * CHEQUER_HEIGHT,
                   6 * CHEQUER_WIDTH, BOARD_HEIGHT - 10 * CHEQUER_HEIGHT - BORDER_HEIGHT * 3))
        return POINT_RIGHT;
    else if (intersects(x0, y0, 0, 0,
                        BEAROFF_WIDTH, BORDER_HEIGHT + 5 * CHEQUER_HEIGHT,
                        6 * CHEQUER_WIDTH, BOARD_HEIGHT - 10 * CHEQUER_HEIGHT - BORDER_HEIGHT * 3))
        return POINT_LEFT;

    for (i = 0; i < 30; i++) {
        point_area(bd, i, &x, &y, &cx, &cy);

        x /= bd->rd->nSize;
        y /= bd->rd->nSize;
        cx /= bd->rd->nSize;
        cy /= bd->rd->nSize;

        /* Adjusted bear-off y slightly (i == 0 and 25) */
        if (y < 6 * CHEQUER_HEIGHT) {
            if (i > 0)
                y -= (BORDER_HEIGHT);
        }
        if (i == 25)
            y -= (BORDER_HEIGHT);

        cy += BORDER_HEIGHT;

        if (intersects(x0, y0, 0, 0, x, y, cx, cy))
            return i;
    }

    resign_position(bd, &xCube, &yCube, NULL);
    if (intersects(x0, y0, 0, 0, xCube, yCube, CUBE_WIDTH, CUBE_HEIGHT))
        return POINT_RESIGN;

    /* Could not find an overlapping point */
    return -1;
}

/* jsc: Given (x0,y0) which is ASSUMED to intersect point, return a
 * non-negative integer i representing the ith chequer position which
 * intersects (x0, y0).  On failure, return -1 */
static int
board_chequer_number(GtkWidget * UNUSED(board), BoardData * bd, int point, int x0, int y0)
{
    int i, y, cx, cy, dy, c_chequer;

    if (point < 0 || point > 27)
        return -1;

    if (bd->rd->nSize == 0)
        return -1;

    x0 /= bd->rd->nSize;
    y0 /= bd->rd->nSize;

    c_chequer = (!point || point == 25) ? 3 : 5;

    cx = CHEQUER_WIDTH;

    y = positions[fClockwise][point][1];
    dy = -positions[fClockwise][point][2];

    if (dy < 0)
        cy = -dy;
    else
        cy = dy;

    /* FIXME: test for border overlap before for() loop to see if we
     * should return 0, and return -1 if the for() loop completes */

    for (i = 1; i <= c_chequer; ++i) {
        /* We use cx+1 and cy+1 because intersects may return 0 at boundary */
        if (intersects(x0, y0, 0, 0, positions[fClockwise][point][0], y, cx + 1, cy + 1))
            return i;

        y += dy;
    }

    /* Didn't intersect any position on the point */
    return 0;
}

#if defined(USE_BOARD3D)
static void
updateBoard(GtkWidget * board, BoardData * bd)
#else
static void
updateBoard(GtkWidget * UNUSED(board), BoardData * bd)
#endif
{
    TanBoard points;
    read_board(bd, points);
    update_gnubg_id(bd, (ConstTanBoard) points);
    update_pipcount(bd, (ConstTanBoard) points);

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        gtk_widget_queue_draw(board);
        updatePieceOccPos(bd, bd->bd3d);
    }
#endif
}

/* ---- SHARK position editor: state changes, undo, checks ---------------------------------------------------------- */

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)

static void update_buttons(BoardData * bd);
static char edit_msg[200];      /* what the last click could not do ("" = nothing to say) */

/* The two sides' checker colours, as the board draws them: the lighter one is called White, the other Black. */
static const char *
edit_colour_name(const BoardData * bd, int iSide)
{
    float lum[2];
    int i;

    for (i = 0; i < 2; i++)
        lum[i] = 0.2126f * bd->rd->aarColour[i][0] + 0.7152f * bd->rd->aarColour[i][1] + 0.0722f * bd->rd->aarColour[i][2];
    if (lum[iSide] == lum[1 - iSide])
        return iSide ? "Black" : "White";
    return lum[iSide] > lum[1 - iSide] ? "White" : "Black";
}

/* iSide: 0 = the top player's checkers (negative points), 1 = the bottom player's */
static int
edit_count_on_board(const BoardData * bd, int colour)
{
    int i, n = 0;

    for (i = 0; i <= 25; i++)
        if (bd->points[i] * colour > 0)
            n += abs(bd->points[i]);
    return n;
}

/* the board as a TanBoard with [0] = top player, [1] = bottom player */
static void
edit_tan_board(const BoardData * bd, TanBoard an)
{
    int i;

    for (i = 0; i < 24; i++) {
        an[0][i] = bd->points[24 - i] < 0 ? (unsigned int) -bd->points[24 - i] : 0;
        an[1][i] = bd->points[i + 1] > 0 ? (unsigned int) bd->points[i + 1] : 0;
    }
    an[0][24] = (unsigned int) abs(bd->points[0]);
    an[1][24] = (unsigned int) abs(bd->points[25]);
}

/* TRUE when the position can be analysed; msg says what is wrong (or is empty) */
static gboolean
edit_check(const BoardData * bd, char *msg, size_t cb)
{
    if (msg && cb)
        msg[0] = 0;
    if (edit_count_on_board(bd, 1) == 0 || edit_count_on_board(bd, -1) == 0) {
        if (msg)
            g_snprintf(msg, cb, "%s", "Each side needs at least one checker on the board or on the bar.");
        return FALSE;
    }
    if ((ed.dice[0] == 0) != (ed.dice[1] == 0)) {
        if (msg)
            g_snprintf(msg, cb, "%s", "Set both dice, or neither (then the cube decision is analyzed).");
        return FALSE;
    }
    if (ed.dice[0] == 0) {
        /* no dice: the cube decision of the player on roll is analyzed; say now when there is none */
        int nMatchTo = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->match)));
        const char *why = NULL;

        if (!ms.fCubeUse)
            why = "The cube is not in use in this game.";
        else if (nMatchTo == 1)
            why = "There is no cube in a 1-point match.";
        else if (bd->crawford && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->crawford)) && nMatchTo)
            why = "There is no cube in the Crawford game.";
        else if (ed.fCubeOwner >= 0 && ed.fCubeOwner != ed.fMove)
            why = "The cube belongs to the other side, so the player on roll cannot double.";
        if (why) {
            if (msg)
                g_snprintf(msg, cb, "%s Set both dice to analyze the move.", why);
            return FALSE;
        }
    }
    return TRUE;
}

static void edit_refresh(BoardData * bd);

static void
edit_say(const char *msg)
{
    g_snprintf(edit_msg, sizeof edit_msg, "%s", msg ? msg : "");
}

static void
edit_snap_take(const BoardData * bd, const int *points, EditSnap * s)
{
    memcpy(s->points, points ? points : bd->points, sizeof s->points);
    s->fMove = ed.fMove;
    s->dice[0] = ed.dice[0];
    s->dice[1] = ed.dice[1];
    s->nCube = ed.nCube;
    s->fCubeOwner = ed.fCubeOwner;
}

static void
edit_snap_put(BoardData * bd, const EditSnap * s)
{
    memcpy(bd->points, s->points, sizeof bd->points);
    ed.fMove = s->fMove;
    ed.dice[0] = s->dice[0];
    ed.dice[1] = s->dice[1];
    ed.nCube = s->nCube;
    ed.fCubeOwner = s->fCubeOwner;
}

/* Remember how things were before a change (points = the board before it, NULL = as it is now). */
static void
edit_push_undo(BoardData * bd, const int *points)
{
    if (ed.nUndo >= EDIT_UNDO_MAX) {
        memmove(&ed.undo[0], &ed.undo[1], sizeof(EditSnap) * (EDIT_UNDO_MAX - 1));
        ed.nUndo--;
    }
    edit_snap_take(bd, points, &ed.undo[ed.nUndo++]);
    ed.nRedo = 0;
}

static void
edit_undo(BoardData * bd)
{
    if (ed.nUndo <= 0)
        return;
    edit_snap_take(bd, NULL, &ed.redo[ed.nRedo++]);
    edit_snap_put(bd, &ed.undo[--ed.nUndo]);
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_redo(BoardData * bd)
{
    if (ed.nRedo <= 0)
        return;
    edit_snap_take(bd, NULL, &ed.undo[ed.nUndo++]);
    edit_snap_put(bd, &ed.redo[--ed.nRedo]);
    edit_say(NULL);
    edit_refresh(bd);
}

extern void
board_edit_undo(void)
{
    if (ed.active)
        edit_undo(BOARD(pwBoard)->board_data);
}

extern void
board_edit_redo(void)
{
    if (ed.active)
        edit_redo(BOARD(pwBoard)->board_data);
}

/* put the editor's position on the board and update everything that shows it */
static void
edit_refresh(BoardData * bd)
{
    TanBoard an;
    char sz[512];
    int i;

    edit_tan_board(bd, an);
    FIBSBoard(sz, an, ed.fMove, ap[1].szName, ap[0].szName, ms.nMatchTo, ms.anScore[1], ms.anScore[0],
              (int) ed.dice[0], (int) ed.dice[1], ed.nCube, ed.fCubeOwner, 0, ed.fMove, ms.fCrawford,
              bd->nchequers ? bd->nchequers : 15, ms.fPostCrawford);
    board_set(BOARD(pwBoard), sz, 0, ms.fCubeUse);
    bd->computer_turn = 0;
    update_buttons(bd);
    if (bd->rd->nSize != 0) {
        for (i = 0; i < 28; i++)
            board_invalidate_point(bd, i);
        gtk_widget_queue_draw(bd->drawing_area);
    }
    board_edit_update_panel(bd);
}

/* ---- adding, removing, moving checkers ---- */

static void
edit_add(BoardData * bd, int n)
{
    int c = ed.colour, tray = c > 0 ? 26 : 27, before[28];
    char sz[160];

    if (n == (c > 0 ? 0 : 25)) {
        edit_say("That bar is for the other side's checkers.");
        board_edit_update_panel(bd);
        return;
    }
    if (bd->points[n] * c < 0) {
        edit_say("That point holds the other side's checkers. Remove them first.");
        board_edit_update_panel(bd);
        return;
    }
    if (bd->points[tray] == 0) {
        g_snprintf(sz, sizeof sz, "All %d %s checkers are already on the board. Remove one first.", bd->nchequers,
                   edit_colour_name(bd, c > 0 ? 1 : 0));
        edit_say(sz);
        board_edit_update_panel(bd);
        return;
    }
    memcpy(before, bd->points, sizeof before);
    edit_push_undo(bd, before);
    bd->points[tray] -= c;
    bd->points[n] += c;
    edit_say(NULL);
    playSound(SOUND_CHEQUER);
    edit_refresh(bd);
}

/* where the pointer is: a point 0..25 (with slot = which checker place of it), a tray 26 / 27, or something else */
static int
edit_hit(GtkWidget * board, BoardData * bd, int x, int y, int *pslot)
{
    int n;

    *pslot = -1;
#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        GtkAllocation allocation;

        gtk_widget_get_allocation(board, &allocation);
        y = allocation.height - y;
        n = BoardPoint3d(bd, x, y);
        if (n >= 0 && n <= 25)
            *pslot = BoardSubPoint3d(bd, x, y, n);
        return n;
    }
#endif
    n = board_point_with_border(board, bd, x, y);
    if (n >= 0 && n <= 25)
        *pslot = board_chequer_number(board, bd, n, x, y);
    return n;
}

/* Left button down: on an empty place of a point one checker of the chosen colour is added; on a checker (or on the
 * tray, which holds the checkers that are not on the board) the checker is picked up, and the release decides. */
static gboolean
edit_press(GtkWidget * board, BoardData * bd, GdkEventButton * event)
{
    int x = (int) event->x, y = (int) event->y, n, slot;

    edit_say(NULL);
    if (event->button != 1) {
        board_edit_update_panel(bd);
        return TRUE;
    }
    n = edit_hit(board, bd, x, y, &slot);
    if (n == 26 || n == 27) {
        if (bd->points[n] == 0) {
            board_edit_update_panel(bd);
            return TRUE;
        }
    } else if (n >= 0 && n <= 25) {
        if (bd->points[n] == 0 || slot < 1 || slot > abs(bd->points[n])) {
            edit_add(bd, n);
            return TRUE;
        }
    } else {
        board_edit_update_panel(bd);
        return TRUE;
    }

    bd->drag_button = 1;
    bd->click_time = gdk_event_get_time((GdkEvent *) event);
    bd->DragTargetHelp = 0;
    board_start_drag(board, bd, n, x, y);
    board_drag(board, bd, x, y);
    return TRUE;
}

static gboolean
edit_release(GtkWidget * board, BoardData * bd, GdkEventButton * event)
{
    int x = (int) event->x, y = (int) event->y, src, c, tray, dest, slot;
    gboolean fMoved = FALSE;
    guint32 dt;

    if (bd->drag_point < 0)
        return TRUE;

#if defined(USE_BOARD3D)
    if (!display_is_3d(bd->rd))
#endif
        board_end_drag(board, bd);

    src = bd->drag_point;
    c = bd->drag_colour;
    tray = c > 0 ? 26 : 27;
    dest = edit_hit(board, bd, x, y, &slot);
    dt = gdk_event_get_time((GdkEvent *) event) - bd->click_time;
    bd->drag_point = -1;
    bd->DragTargetHelp = 0;

    if (dest == 26 || dest == 27 || dest == POINT_UNUSED0 || dest == POINT_UNUSED1)
        dest = tray;            /* dropped on a tray: the checker leaves the board */
    else if (dest == src && dt < CLICK_TIME)
        dest = tray;            /* a click on a checker removes it */

    if (dest == tray) {
        if (src != tray) {
            bd->points[tray] += c;
            fMoved = TRUE;
        } else
            bd->points[src] += c;
    } else if (dest >= 0 && dest <= 25 && dest != src) {
        if (dest == (c > 0 ? 0 : 25)) {
            edit_say("That bar is for the other side's checkers.");
            bd->points[src] += c;
        } else if (bd->points[dest] * c < 0) {
            edit_say("That point holds the other side's checkers. Remove them first.");
            bd->points[src] += c;
        } else {
            bd->points[dest] += c;
            fMoved = TRUE;
        }
    } else
        bd->points[src] += c;   /* nowhere (or back where it came from): it goes back */

    if (fMoved) {
        edit_push_undo(bd, bd->preDrag);
        playSound(SOUND_CHEQUER);
    }
    edit_refresh(bd);
    return TRUE;
}

static gboolean
edit_motion(GtkWidget * board, BoardData * bd, GdkEventMotion * event)
{
    if (bd->drag_point >= 0)
        board_drag(board, bd, (int) event->x, (int) event->y);
    return TRUE;
}

/* ---- the edit panel above the board ---- */

#define EDIT_CSS \
    ".shark-edit-panel { background-color: #FFF4D6; border-bottom: 2px solid #E0A800; padding: 6px 12px; }" \
    ".shark-edit-title { font-weight: bold; font-size: 15px; color: #7A5200; }" \
    ".shark-edit-status { color: #0C447C; }" \
    ".shark-edit-warn { color: #A32D2D; font-weight: bold; }" \
    ".shark-edit-label { color: #0C447C; font-weight: bold; }" \
    ".shark-edit-big { min-height: 34px; padding: 4px 22px; font-weight: bold; font-size: 14px; }"

static void
edit_set_names(BoardData * bd)
{
    int i;
    char sz[120];

    ed.fBusy = TRUE;
    for (i = 0; i < 2; i++) {
        GtkWidget *lab;

        g_snprintf(sz, sizeof sz, "%s", edit_colour_name(bd, i));
        lab = g_object_get_data(G_OBJECT(ed.bColour[i]), "label");
        gtk_label_set_text(GTK_LABEL(lab), sz);
        lab = g_object_get_data(G_OBJECT(ed.bRoll[i]), "label");
        gtk_label_set_text(GTK_LABEL(lab), sz);
        g_snprintf(sz, sizeof sz, "%s's checkers", i ? ap[1].szName : ap[0].szName);
        gtk_widget_set_tooltip_text(ed.bColour[i], sz);
        g_snprintf(sz, sizeof sz, "%s is on roll", i ? ap[1].szName : ap[0].szName);
        gtk_widget_set_tooltip_text(ed.bRoll[i], sz);
    }
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(ed.cOwner));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ed.cOwner), "Centre");
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ed.cOwner), edit_colour_name(bd, 0));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ed.cOwner), edit_colour_name(bd, 1));
    ed.fBusy = FALSE;
}

extern void
board_edit_update_panel(BoardData * bd)
{
    char msg[200];
    gboolean ok;
    int k;

    if (!ed.active || !ed.panel)
        return;

    ed.fBusy = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ed.bColour[ed.colour > 0 ? 1 : 0]), TRUE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ed.bRoll[ed.fMove ? 1 : 0]), TRUE);
    for (k = 0; k < 2; k++)
        gtk_combo_box_set_active(GTK_COMBO_BOX(ed.cDie[k]), (int) ed.dice[k]);
    {
        int e = 0, v = ed.nCube;

        while (v > 1 && e < 6) {
            v >>= 1;
            e++;
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(ed.cCube), e);
        gtk_combo_box_set_active(GTK_COMBO_BOX(ed.cOwner), ed.fCubeOwner < 0 ? 0 : ed.fCubeOwner == 0 ? 1 : 2);
    }
    {
        gboolean fCube = ms.fCubeUse && !(bd->crawford && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->crawford)));

        gtk_widget_set_sensitive(ed.cCube, fCube);
        gtk_widget_set_sensitive(ed.cOwner, fCube);
    }
    gtk_widget_set_sensitive(ed.bUndo, ed.nUndo > 0);
    gtk_widget_set_sensitive(ed.bRedo, ed.nRedo > 0);
    ed.fBusy = FALSE;

    ok = edit_check(bd, msg, sizeof msg);
    gtk_widget_set_sensitive(ed.bAnalyze, ok);
    {
        GtkStyleContext *sc = gtk_widget_get_style_context(ed.status);

        if (edit_msg[0]) {
            gtk_label_set_text(GTK_LABEL(ed.status), edit_msg);
            gtk_style_context_add_class(sc, "shark-edit-warn");
            gtk_style_context_remove_class(sc, "shark-edit-status");
        } else if (!ok) {
            gtk_label_set_text(GTK_LABEL(ed.status), msg);
            gtk_style_context_add_class(sc, "shark-edit-warn");
            gtk_style_context_remove_class(sc, "shark-edit-status");
        } else {
            gtk_label_set_text(GTK_LABEL(ed.status),
                               "Click a point to add a checker. Click a checker to remove it. Drag a checker to move it.");
            gtk_style_context_remove_class(sc, "shark-edit-warn");
            gtk_style_context_add_class(sc, "shark-edit-status");
        }
    }
}

static void
edit_colour_toggled(GtkToggleButton * tb, gpointer p)
{
    if (ed.fBusy || !gtk_toggle_button_get_active(tb))
        return;
    ed.colour = GPOINTER_TO_INT(p) ? 1 : -1;
    edit_say(NULL);
    board_edit_update_panel(BOARD(pwBoard)->board_data);
}

static void
edit_roll_toggled(GtkToggleButton * tb, gpointer p)
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    int f = GPOINTER_TO_INT(p) ? 1 : 0;

    if (ed.fBusy || !gtk_toggle_button_get_active(tb) || ed.fMove == f)
        return;
    edit_push_undo(bd, NULL);
    ed.fMove = f;
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_die_changed(GtkComboBox * cb, gpointer p)
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    int k = GPOINTER_TO_INT(p), v = gtk_combo_box_get_active(cb);

    if (ed.fBusy || v < 0 || (guint) v == ed.dice[k])
        return;
    edit_push_undo(bd, NULL);
    ed.dice[k] = (guint) v;
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_cube_changed(GtkComboBox * cb, gpointer UNUSED(p))
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    int e = gtk_combo_box_get_active(cb);

    if (ed.fBusy || e < 0 || ed.nCube == (1 << e))
        return;
    edit_push_undo(bd, NULL);
    ed.nCube = 1 << e;
    if (ed.nCube == 1)
        ed.fCubeOwner = -1;
    else if (ed.fCubeOwner < 0)
        ed.fCubeOwner = ed.fMove;       /* a cube above 1 is always owned by somebody: the player on roll */
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_owner_changed(GtkComboBox * cb, gpointer UNUSED(p))
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    int i = gtk_combo_box_get_active(cb), owner = i - 1;

    if (ed.fBusy || i < 0 || ed.fCubeOwner == owner)
        return;
    edit_push_undo(bd, NULL);
    ed.fCubeOwner = owner;
    if (owner < 0)
        ed.nCube = 1;           /* a cube in the centre is at 1 */
    else if (ed.nCube == 1)
        ed.nCube = 2;           /* a cube at 1 belongs to nobody */
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_clear_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    int i;

    edit_push_undo(bd, NULL);
    for (i = 0; i < 26; i++)
        bd->points[i] = 0;
    bd->points[26] = bd->nchequers;
    bd->points[27] = -bd->nchequers;
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_start_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    TanBoard an;
    int i, n0 = 0, n1 = 0;

    edit_push_undo(bd, NULL);
    InitBoard(an, ms.bgv);
    for (i = 0; i < 28; i++)
        bd->points[i] = 0;
    for (i = 0; i < 24; i++) {
        if (an[1][i])
            bd->points[i + 1] = (int) an[1][i];
        if (an[0][i])
            bd->points[24 - i] = -(int) an[0][i];
    }
    bd->points[25] = (int) an[1][24];
    bd->points[0] = -(int) an[0][24];
    for (i = 0; i <= 25; i++) {
        if (bd->points[i] > 0)
            n1 += bd->points[i];
        else
            n0 -= bd->points[i];
    }
    bd->points[26] = bd->nchequers - n1;
    bd->points[27] = -(bd->nchequers - n0);
    ed.fMove = 1;
    ed.dice[0] = ed.dice[1] = 0;
    ed.nCube = 1;
    ed.fCubeOwner = -1;
    edit_say(NULL);
    edit_refresh(bd);
}

static void
edit_undo_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    board_edit_undo();
}

static void
edit_redo_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    board_edit_redo();
}

static void
edit_back_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    ToolbarEditStop(TRUE);
}

static void
edit_analyze_clicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKEditAnalyze();
}

static gboolean
edit_chip_draw(GtkWidget * UNUSED(w), cairo_t * cr, gpointer p)
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    const float *c = bd->rd->aarColour[GPOINTER_TO_INT(p) ? 1 : 0];

    cairo_arc(cr, 11, 11, 8.5, 0, 2 * G_PI);
    cairo_set_source_rgb(cr, c[0], c[1], c[2]);
    cairo_fill_preserve(cr);
    cairo_set_source_rgb(cr, 0.05, 0.17, 0.32);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    return FALSE;
}

static GtkWidget *
edit_side_button(GtkWidget * group_with, int iSide, GCallback cb)
{
    GtkWidget *rb = group_with ? gtk_radio_button_new_from_widget(GTK_RADIO_BUTTON(group_with)) : gtk_radio_button_new(NULL);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *chip = gtk_drawing_area_new(), *lab = gtk_label_new("");

    gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(rb), FALSE);
    gtk_widget_set_size_request(chip, 22, 22);
    g_signal_connect(chip, "draw", G_CALLBACK(edit_chip_draw), GINT_TO_POINTER(iSide));
    gtk_box_pack_start(GTK_BOX(box), chip, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), lab, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(rb), box);
    g_object_set_data(G_OBJECT(rb), "label", lab);
    g_signal_connect(rb, "toggled", cb, GINT_TO_POINTER(iSide));
    return rb;
}

static GtkWidget *
edit_label(const char *text)
{
    GtkWidget *l = gtk_label_new(text);

    gtk_style_context_add_class(gtk_widget_get_style_context(l), "shark-edit-label");
    return l;
}

static GtkWidget *
edit_button(const char *text, GCallback cb)
{
    GtkWidget *b = gtk_button_new_with_label(text);

    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

/* the panel, made once; shown only while a position is edited */
extern GtkWidget *
board_edit_panel_new(void)
{
    GtkWidget *panel, *row1, *row2, *title, *bBack, *box;
    GtkCssProvider *prov;
    int k;
    char sz[8];

    if (ed.panel)
        return ed.panel;

    prov = gtk_css_provider_new();
    gtk_css_provider_load_from_data(prov, EDIT_CSS, -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(prov),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
    g_object_unref(prov);

    panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_style_context_add_class(gtk_widget_get_style_context(panel), "shark-edit-panel");

    /* row 1: what this is, what to do, the two big buttons */
    row1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    title = gtk_label_new("EDIT POSITION");
    gtk_style_context_add_class(gtk_widget_get_style_context(title), "shark-edit-title");
    gtk_box_pack_start(GTK_BOX(row1), title, FALSE, FALSE, 0);
    ed.status = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(ed.status), 0.0f);
    gtk_label_set_line_wrap(GTK_LABEL(ed.status), TRUE);
    gtk_box_pack_start(GTK_BOX(row1), ed.status, TRUE, TRUE, 0);
    bBack = edit_button("Back to the game", G_CALLBACK(edit_back_clicked));
    gtk_style_context_add_class(gtk_widget_get_style_context(bBack), "shark-edit-big");
    gtk_widget_set_tooltip_text(bBack, "Leave edit mode. The game is shown again exactly as it was.");
    gtk_box_pack_end(GTK_BOX(row1), bBack, FALSE, FALSE, 0);
    ed.bAnalyze = edit_button("Analyze this position", G_CALLBACK(edit_analyze_clicked));
    gtk_style_context_add_class(gtk_widget_get_style_context(ed.bAnalyze), "shark-edit-big");
    gtk_style_context_add_class(gtk_widget_get_style_context(ed.bAnalyze), "suggested-action");
    gtk_widget_set_tooltip_text(ed.bAnalyze, "Finish editing and analyze the position you have set up.");
    gtk_box_pack_end(GTK_BOX(row1), ed.bAnalyze, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(panel), row1, FALSE, FALSE, 0);

    /* row 2: the tools */
    row2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    gtk_box_pack_start(GTK_BOX(row2), edit_label("Add checkers:"), FALSE, FALSE, 0);
    ed.bColour[0] = edit_side_button(NULL, 0, G_CALLBACK(edit_colour_toggled));
    ed.bColour[1] = edit_side_button(ed.bColour[0], 1, G_CALLBACK(edit_colour_toggled));
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(box), ed.bColour[0], FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ed.bColour[1], FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), box, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(row2), edit_label("On roll:"), FALSE, FALSE, 8);
    ed.bRoll[0] = edit_side_button(NULL, 0, G_CALLBACK(edit_roll_toggled));
    ed.bRoll[1] = edit_side_button(ed.bRoll[0], 1, G_CALLBACK(edit_roll_toggled));
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(box), ed.bRoll[0], FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), ed.bRoll[1], FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), box, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(row2), edit_label("Dice:"), FALSE, FALSE, 8);
    for (k = 0; k < 2; k++) {
        int v;

        ed.cDie[k] = gtk_combo_box_text_new();
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ed.cDie[k]), "-");
        for (v = 1; v <= 6; v++) {
            g_snprintf(sz, sizeof sz, "%d", v);
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ed.cDie[k]), sz);
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(ed.cDie[k]), 0);
        g_signal_connect(ed.cDie[k], "changed", G_CALLBACK(edit_die_changed), GINT_TO_POINTER(k));
        gtk_widget_set_tooltip_text(ed.cDie[k], "Set both dice, or leave both at - to analyze the cube decision.");
        gtk_box_pack_start(GTK_BOX(row2), ed.cDie[k], FALSE, FALSE, 0);
    }

    gtk_box_pack_start(GTK_BOX(row2), edit_label("Cube:"), FALSE, FALSE, 8);
    ed.cCube = gtk_combo_box_text_new();
    for (k = 0; k <= 6; k++) {
        g_snprintf(sz, sizeof sz, "%d", 1 << k);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ed.cCube), sz);
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(ed.cCube), 0);
    g_signal_connect(ed.cCube, "changed", G_CALLBACK(edit_cube_changed), NULL);
    gtk_box_pack_start(GTK_BOX(row2), ed.cCube, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row2), edit_label("owned by"), FALSE, FALSE, 0);
    ed.cOwner = gtk_combo_box_text_new();
    g_signal_connect(ed.cOwner, "changed", G_CALLBACK(edit_owner_changed), NULL);
    gtk_box_pack_start(GTK_BOX(row2), ed.cOwner, FALSE, FALSE, 0);

    ed.bUndo = edit_button("Undo", G_CALLBACK(edit_undo_clicked));
    ed.bRedo = edit_button("Redo", G_CALLBACK(edit_redo_clicked));
    gtk_box_pack_end(GTK_BOX(row2), edit_button("Start position", G_CALLBACK(edit_start_clicked)), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row2), edit_button("Clear board", G_CALLBACK(edit_clear_clicked)), FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row2), ed.bRedo, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(row2), ed.bUndo, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(panel), row2, FALSE, FALSE, 0);

    ed.panel = panel;
    gtk_widget_show_all(panel);
    gtk_widget_set_no_show_all(panel, TRUE);
    gtk_widget_hide(panel);
    return panel;
}

/* ---- entering and leaving ---- */

extern gboolean
board_edit_active(void)
{
    return ed.active;
}

/* the match length or the Crawford box was changed: what can be analyzed may have changed */
static void
edit_match_widget_changed(GtkWidget * UNUSED(w), gpointer UNUSED(p))
{
    if (ed.active)
        board_edit_update_panel(BOARD(pwBoard)->board_data);
}

extern void
board_edit_enter(BoardData * bd)
{
    int e;
    static gboolean fConnected = FALSE;

    if (ed.active || !ed.panel)
        return;

    if (!fConnected) {
        fConnected = TRUE;
        g_signal_connect(bd->match, "value-changed", G_CALLBACK(edit_match_widget_changed), NULL);
        if (bd->crawford)
            g_signal_connect(bd->crawford, "toggled", G_CALLBACK(edit_match_widget_changed), NULL);
    }

    ed.active = TRUE;
    ed.colour = 1;
    ed.nUndo = ed.nRedo = 0;
    edit_msg[0] = 0;
    bd->drag_point = -1;
    ed.fMove = bd->turn > 0 ? 1 : bd->turn < 0 ? 0 : (ms.fMove ? 1 : 0);
    if (bd->diceShown == DICE_ON_BOARD && bd->diceRoll[0] >= 1 && bd->diceRoll[0] <= 6 && bd->diceRoll[1] >= 1
        && bd->diceRoll[1] <= 6) {
        ed.dice[0] = bd->diceRoll[0];
        ed.dice[1] = bd->diceRoll[1];
    } else
        ed.dice[0] = ed.dice[1] = 0;
    ed.nCube = ms.nCube > 0 ? ms.nCube : 1;
    for (e = 1; e < 64 && e < ed.nCube; e <<= 1);
    ed.nCube = MIN(e, 64);
    ed.fCubeOwner = (ed.nCube > 1 && ms.fCubeOwner >= 0) ? ms.fCubeOwner : -1;
    if (ed.nCube == 1)
        ed.fCubeOwner = -1;

    /* the score, the match length and the Crawford / Jacoby boxes can be set; the names stay */
    gtk_multiview_set_current(GTK_MULTIVIEW(bd->mscore0), bd->score0);
    gtk_multiview_set_current(GTK_MULTIVIEW(bd->mscore1), bd->score1);
    gtk_multiview_set_current(GTK_MULTIVIEW(bd->mmatch), bd->match);
    if (bd->crawford)
        gtk_widget_set_sensitive(bd->crawford, TRUE);
    if (bd->jacoby)
        gtk_widget_set_sensitive(bd->jacoby, TRUE);
    bd->grayBoard = FALSE;

    /* Close hint window */
    DestroyPanel(WINDOW_HINT);

    edit_set_names(bd);
    gtk_widget_show(ed.panel);
    edit_refresh(bd);
    gtk_widget_queue_resize(GTK_WIDGET(pwBoard));
}

/* fRestore: show the game in the program again (as it was); otherwise the caller shows what comes next */
extern void
board_edit_leave(BoardData * bd, int fRestore)
{
    if (!ed.active)
        return;

    ed.active = FALSE;
    bd->drag_point = -1;
    if (ed.panel)
        gtk_widget_hide(ed.panel);

    gtk_multiview_set_current(GTK_MULTIVIEW(bd->mscore0), bd->lscore0);
    gtk_multiview_set_current(GTK_MULTIVIEW(bd->mscore1), bd->lscore1);
    gtk_multiview_set_current(GTK_MULTIVIEW(bd->mmatch), bd->lmatch);
    if (bd->crawford)
        gtk_widget_set_sensitive(bd->crawford, FALSE);
    if (bd->jacoby)
        gtk_widget_set_sensitive(bd->jacoby, FALSE);

    if (fRestore)
        ShowBoard();
    update_buttons(bd);
    gtk_widget_queue_resize(GTK_WIDGET(pwBoard));
    gtk_widget_queue_draw(bd->drawing_area);
}

/* "posid:matchid" of the edited position (what "set gnubgid" takes); FALSE (and msg) when it cannot be analysed */
extern gboolean
board_edit_make_id(BoardData * bd, char *sz, size_t cb, char *msg, size_t cbmsg)
{
    TanBoard an;
    int anScore[2], nMatchTo, crawford = FALSE, jacoby = FALSE, nCube = ed.nCube, owner = ed.fCubeOwner;
    char szPos[32], szMatch[64];

    if (!ed.active || !edit_check(bd, msg, cbmsg))
        return FALSE;

    edit_tan_board(bd, an);
    if (!ed.fMove)
        SwapSides(an);          /* [1] = the player on roll */
    anScore[0] = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->score0)));
    anScore[1] = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->score1)));
    nMatchTo = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->match)));
    if (bd->crawford)
        crawford = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->crawford));
    if (bd->jacoby)
        jacoby = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->jacoby));
    if (nMatchTo) {
        jacoby = FALSE;
        if (anScore[0] >= nMatchTo || anScore[1] >= nMatchTo)
            anScore[0] = anScore[1] = 0;
    } else
        crawford = FALSE;
    if (crawford || !ms.fCubeUse) {
        nCube = 1;
        owner = -1;
    }

    g_snprintf(szPos, sizeof szPos, "%s", PositionID((ConstTanBoard) an));
    g_snprintf(szMatch, sizeof szMatch, "%s",
               MatchID(ed.dice, ed.fMove, 0, 0, ed.fMove, owner, crawford, nMatchTo, anScore, nCube, jacoby, GAME_PLAYING));
    g_snprintf(sz, cb, "%s:%s", szPos, szMatch);
    return TRUE;
}

/* Ctrl+Z / Ctrl+Y and Escape-free keyboard access while editing */
extern void
board_edit_set_roll(int fMove)
{
    BoardData *bd = BOARD(pwBoard)->board_data;

    if (!ed.active || ed.fMove == (fMove ? 1 : 0))
        return;
    edit_push_undo(bd, NULL);
    ed.fMove = fMove ? 1 : 0;
    edit_say(NULL);
    edit_refresh(bd);
}

#endif                          /* GTK3 position editor */

static int
ForcedMove(TanBoard anBoard, unsigned int anDice[2])
{

    movelist ml;

    GenerateMoves(&ml, (ConstTanBoard) anBoard, anDice[0], anDice[1], FALSE);

    if (ml.cMoves == 1) {

        ApplyMove(anBoard, ml.amMoves[0].anMove, TRUE);
        return TRUE;

    } else
        return FALSE;

}

static int
GreedyBearoff(TanBoard anBoard, unsigned int anDice[2])
{

    movelist ml;
    unsigned int i, iMove, cMoves;

    /* check for all chequers inside home quadrant */

    for (i = 6; i < 25; ++i)
        if (anBoard[1][i])
            return FALSE;

    cMoves = (anDice[0] == anDice[1]) ? 4 : 2;

    GenerateMoves(&ml, (ConstTanBoard) anBoard, anDice[0], anDice[1], FALSE);

    for (i = 0; i < ml.cMoves; i++)
        for (iMove = 0; iMove < cMoves; iMove++)
            if ((ml.amMoves[i].anMove[iMove << 1] < 0) || (ml.amMoves[i].anMove[(iMove << 1) + 1] != -1))
                /* not a bearoff move */
                break;
            else if (iMove == cMoves - 1) {
                /* All dice bear off */
                ApplyMove(anBoard, ml.amMoves[i].anMove, TRUE);
                return TRUE;
            }

    return FALSE;

}

extern int
UpdateMove(BoardData * bd, TanBoard anBoard)
{

    int old_points[28];
    int i, j;
    int an[28];
    int rc;

    memcpy(old_points, bd->points, sizeof old_points);

    write_board(bd, anBoard);

    for (i = 0, j = 0; i < 28; ++i)
        if (old_points[i] != bd->points[i])
            an[j++] = i;

    if ((rc = update_move(bd)))
        /* illegal move */
        memcpy(bd->points, old_points, sizeof old_points);

    /* Show move */
#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        updatePieceOccPos(bd, bd->bd3d);
        DrawScene3d(bd->bd3d);
    } else
#endif
    {
        for (i = 0; i < j; ++i)
            board_invalidate_point(bd, an[i]);
    }

    return rc;

}

#if !GTK_CHECK_VERSION(4,0,0)
static void
ShowBoardPopup(GdkEventButton * event)
{
    static GtkWidget *boardMenu = NULL;
    if (!boardMenu) {
        GtkWidget *menu_item;
        boardMenu = gtk_menu_new();

        menu_item = gtk_menu_item_new_with_label(_("Undo Move"));
        gtk_menu_shell_append(GTK_MENU_SHELL(boardMenu), menu_item);
        gtk_widget_show(menu_item);
        g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(GTKUndoUser), NULL);

        menu_item = gtk_menu_item_new();
        gtk_menu_shell_append(GTK_MENU_SHELL(boardMenu), menu_item);
        gtk_widget_show(menu_item);

        menu_item = gtk_menu_item_new_with_label(_("Score Sheet"));
        gtk_menu_shell_append(GTK_MENU_SHELL(boardMenu), menu_item);
        gtk_widget_show(menu_item);
        g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(GTKShowScoreSheet), NULL);
    }
#if GTK_CHECK_VERSION(3,22,0)
    gtk_menu_popup_at_pointer(GTK_MENU(boardMenu), (GdkEvent *)event);
#else
    gtk_menu_popup(GTK_MENU(boardMenu), NULL, NULL, NULL, NULL, event->button, event->time);
#endif
}
#endif

#if GTK_CHECK_VERSION(4,0,0)
extern void
board_button_press(
    GtkGestureClick *gesture, int n_press, double x, double y, BoardData *bd)
{
    // TODO
}
#else
extern gboolean
board_button_press(GtkWidget * board, GdkEventButton * event, BoardData * bd)
{
    int x = (int) event->x;
    int y = (int) event->y;
    int editing = ToolbarIsEditing(pwToolbar);

#if GTK_CHECK_VERSION(3,0,0)
    board_action_hover(bd, x, y);
#endif
    int numOnPoint;

    /* Ignore double-clicks and multiple presses */
    if (event->type != GDK_BUTTON_PRESS || bd->drag_point >= 0)
        return TRUE;

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* Edit position: the editor has its own click rules (nothing else on the board reacts) */
    if (ed.active)
        return edit_press(board, bd, event);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    /* Roll / Double / Take / Pass buttons painted on the board */
    if (event->button == 1) {
        int a = board_action_at(bd, x, y);

        if (a >= 0) {
            board_action_run(a);
            return TRUE;
        }
    }
#endif

    if (!bd->playing) {
        if (GTKInReviewMode())
            return TRUE;        /* analysing: a click on the board does nothing (no roll, no beep) */
        if (quick_roll() == 0)
            board_beep(bd);
        return TRUE;
    }
#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {        /* Ignore clicks when animating */
        GtkAllocation allocation;

        if (Animating3d(bd->bd3d))
            return TRUE;

        gtk_widget_get_allocation(board, &allocation);
        /* Reverse screen y coords for openGL */
        y = allocation.height - y;
        bd->drag_point = BoardPoint3d(bd, x, y);
    } else
#endif
    if (editing && !(event->state & GDK_CONTROL_MASK))
        bd->drag_point = board_point_with_border(board, bd, x, y);
    else
        bd->drag_point = board_point(board, bd, x, y);

    bd->click_time = gdk_event_get_time((GdkEvent *) event);
    bd->drag_button = event->button;
    bd->DragTargetHelp = 0;

    /* Set dice in editing mode */
    if (editing && (bd->drag_point == POINT_DICE || bd->drag_point == POINT_LEFT || bd->drag_point == POINT_RIGHT)) {
        if (bd->drag_point == POINT_LEFT && bd->turn != -1)
            UserCommand("set turn 0");
        else if (bd->drag_point == POINT_RIGHT && bd->turn != 1)
            UserCommand("set turn 1");

        /* Avoid dragging after selection causing pieces to appear */
        bd->drag_point = -2;
        GTKSetDice(NULL, 0, NULL);
        return TRUE;
    }

    switch (bd->drag_point) {
    case -1:
        if (event->button == 3) {       /* Show context menu when right click on nothing */
            ShowBoardPopup(event);
            return TRUE;
        }
        /* a click on the board outside the points (the bar, the margin, between the cards): nothing happens, and
         * no beep (the original program beeped here) */
        return TRUE;

    case POINT_CUBE:
        /* Clicked on cube; double. */
        bd->drag_point = -1;

        if (editing) {
            GTKSetCube(NULL, 0, NULL);
            /* Avoid dragging after selection causing pieces to appear */
            bd->drag_point = -2;
        } else if (bd->doubled) {
            switch (event->button) {
            case 1:
                /* left */
                UserCommand("take");
                break;
            case 2:
                /* center */
                if (!bd->match_to)
                    UserCommand("redouble");
                else
                    UserCommand("take");
                break;
            case 3:
            default:
                /* right */
                UserCommand("drop");
                break;

            }
        } else
            UserCommand("double");

        return TRUE;

    case POINT_RESIGN:
#if defined(USE_BOARD3D)
        if (display_is_3d(bd->rd)) {
            StopIdle3d(bd, bd->bd3d);
            /* clicked on resignation symbol */
            updateFlagOccPos(bd, bd->bd3d);
        }
#endif

        bd->drag_point = -1;
        if (bd->resigned && !editing)
            UserCommand(event->button == 1 ? "accept" : "reject");

        return TRUE;

    case POINT_DICE:
#if defined(USE_BOARD3D)
        if (display_is_3d(bd->rd) && bd->diceShown == DICE_BELOW_BOARD) {       /* Click on dice (below board) - shake */
            bd->drag_point = -1;
            if (quick_roll() != 0)
                board_beep(bd);
            return TRUE;
        }
#endif
        bd->drag_point = -1;
        if (event->button == 1) {
            if (ms.gs == GAME_RESIGNED)
                UserCommand("new game");
            else
                /* Clicked on dice; end move. */
                Confirm(bd);
        } else {                /* Other buttons on dice swaps positions. */
            swap_us(bd->diceRoll, bd->diceRoll + 1);

            /* Display swapped dice */
#if defined(USE_BOARD3D)
            if (display_is_3d(bd->rd))
                gtk_widget_queue_draw(board);
            else
#endif
                board_invalidate_dice(bd);
        }
        return TRUE;

    case POINT_LEFT:
    case POINT_RIGHT:
        /* If playing and dice not rolled yet, this code handles
         * rolling the dice if bottom player clicks the right side of
         * the board, or the top player clicks the left side of the
         * board (his/her right side). */
        if (bd->diceShown <= DICE_BELOW_BOARD) {
            /* NB: the UserCommand() call may cause reentrancies,
             * so it is vital to reset bd->drag_point first! */
            bd->drag_point = -1;
            quick_roll();
            return TRUE;
        }
        bd->drag_point = -1;
        return TRUE;

    default:                   /* Points */
        /* Re-roll mode: no moving until Re-roll or Confirm has been chosen */
        if (!editing && RerollPending()) {
            board_beep(bd);
            bd->drag_point = -1;

            return TRUE;
        }

        /* Don't let them move chequers unless the dice have been
         * rolled, or they're editing the board. */
        if (bd->diceShown != DICE_ON_BOARD && !editing) {
            outputl(_("You must roll the dice before you can move."));
            outputx();
            board_beep(bd);
            bd->drag_point = -1;

            return TRUE;
        }

        if (ap[ms.fTurn].pt != PLAYER_HUMAN && !editing) {
            /* calling CommandPlay here may lead to crashes if
             * the click is in the small time frame between end
             * of player turn and next computer turn */
            outputl(_("It is the computer's turn -- type `play' to force it to " "move immediately."));
            outputx();

            board_beep(bd);
            bd->drag_point = -1;

            return TRUE;
        }

        if ((bd->drag_point == POINT_UNUSED0) || (bd->drag_point == POINT_UNUSED1)) {   /* Clicked in un-used bear-off tray */
            bd->drag_point = -1;
            return TRUE;
        }

        /* if nDragPoint is 26 or 27 (i.e. off), bear off as many chequers as possible. */
        if (!editing && bd->drag_point == (53 - bd->turn) / 2) {
            /* user clicked on bear-off tray: try to bear-off chequers or
             * show forced move */
            TanBoard anBoard;

            memcpy(anBoard, msBoard(), sizeof(TanBoard));

            bd->drag_colour = bd->turn;
            bd->drag_point = -1;

            if (ForcedMove(anBoard, bd->diceRoll) || GreedyBearoff(anBoard, bd->diceRoll)) {
                int old_points[28];
                memcpy(old_points, bd->points, sizeof old_points);

                /* we've found a move: update board  */
                if (UpdateMove(bd, anBoard)) {
                    /* should not happen as ForcedMove and GreedyBearoff
                     * always return legal moves */
                    g_assert_not_reached();
                }
                /* Play a sound if any chequers have moved */
                if (memcmp(old_points, bd->points, sizeof old_points) != 0) {
                    playSound(SOUND_CHEQUER);
                    board_undo_push(bd, old_points);
                }
            }
            return TRUE;
        }

        /* How many chequers on clicked point */
        numOnPoint = bd->points[bd->drag_point];

        /* Click on an empty point or opponent blot; try to make the point. */
        if (!editing && bd->drag_point <= 24 && (numOnPoint == 0 || numOnPoint == -bd->turn)) {
            int n[2], bar;
            int old_points[28];
            TanBoard points;
            positionkey key;

            memcpy(old_points, bd->points, sizeof old_points);

            bd->drag_colour = bd->turn;
            bar = bd->drag_colour == bd->colour ? 25 - bd->bar : bd->bar;

            if (bd->diceRoll[0] == bd->diceRoll[1]) {
                /* Rolled a double; find the two closest chequers to make
                 * the point. */
                int c = 0;
                int i;

                n[0] = n[1] = -1;

                for (i = 0; i < 4 && c < 2; i++) {
                    int j = bd->drag_point + bd->diceRoll[0] * bd->drag_colour * (i + 1);

                    if (j < 0 || j > 25)
                        break;

                    while (c < 2 && bd->points[j] * bd->drag_colour > 0) {
                        /* temporarily take chequer, so it's not used again */
                        bd->points[j] -= bd->drag_colour;
                        n[c++] = j;
                    }
                }

                /* replace chequers removed above */
                for (i = 0; i < c; i++)
                    bd->points[n[i]] += bd->drag_colour;
            } else {
                /* Rolled a non-double; take one chequer from each point
                 * indicated by the dice. */
                n[0] = bd->drag_point + bd->diceRoll[0] * bd->drag_colour;
                n[1] = bd->drag_point + bd->diceRoll[1] * bd->drag_colour;
            }

            if (n[0] >= 0 && n[0] <= 25 && n[1] >= 0 && n[1] <= 25 &&
                bd->points[n[0]] * bd->drag_colour > 0 && bd->points[n[1]] * bd->drag_colour > 0) {
                /* the point can be made */
                if (bd->points[bd->drag_point])
                    /* hitting the opponent in the process */
                    bd->points[bar] -= bd->drag_colour;

                bd->points[n[0]] -= bd->drag_colour;
                bd->points[n[1]] -= bd->drag_colour;
                bd->points[bd->drag_point] = bd->drag_colour << 1;

                read_board(bd, points);
                PositionKey((ConstTanBoard) points, &key);

                if (!update_move(bd)) { /* Show Move */
#if defined(USE_BOARD3D)
                    if (display_is_3d(bd->rd)) {
                        updatePieceOccPos(bd, bd->bd3d);
                        gtk_widget_queue_draw(board);
                    } else
#endif
                    {
                        board_invalidate_point(bd, n[0]);
                        board_invalidate_point(bd, n[1]);
                        board_invalidate_point(bd, bd->drag_point);
                        board_invalidate_point(bd, bar);
                    }

                    playSound(SOUND_CHEQUER);
                    board_undo_push(bd, old_points);        /* one click moved two chequers: Undo takes both back */
                } else {
                    /* the move to make the point wasn't legal; undo it. */
                    memcpy(bd->points, old_points, sizeof bd->points);
                    update_move(bd);
                    board_beep(bd);
                }
            } else
                board_beep(bd);

            bd->drag_point = -1;
            return TRUE;
        }

        if (numOnPoint == 0) {  /* clicked on empty point */
            board_beep(bd);
            bd->drag_point = -1;
            return TRUE;
        }

        bd->drag_colour = numOnPoint < 0 ? -1 : 1;

        /* trying to move opponent's chequer  */
        if (!editing && bd->drag_colour != bd->turn) {
            board_beep(bd);
            bd->drag_point = -1;
            return TRUE;
        }

        /* Start Dragging piece */
        board_start_drag(board, bd, bd->drag_point, x, y);
        board_drag(board, bd, x, y);

        return TRUE;
    }
}
#endif

#if GTK_CHECK_VERSION(4,0,0)
extern void
board_button_release(
    GtkGestureClick *gesture, int n_press, double x, double y, BoardData *bd)
{
    // TODO
}
#else
/*! \brief callback for release of mouse button
 * \param board the GtkBoard
 * \param event the event containing the xy pos
 * \param bd board data
 */
extern gboolean
board_button_release(GtkWidget * board, GdkEventButton * event, BoardData * bd)
{
    int x = (int) event->x;
    int y = (int) event->y;
    int editing = ToolbarIsEditing(pwToolbar);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    if (ed.active)
        return edit_release(board, bd, event);
#endif
#if GTK_CHECK_VERSION(3,0,0)
    board_action_hover(bd, x, y);
#endif
    int release_point;
    int drag_time;
    int legal_point = -1;
    int i, j;

    if (bd->drag_point < 0)
        return TRUE;

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {        /* Reverse screen y coords for OpenGL */
        GtkAllocation allocation;
        gtk_widget_get_allocation(board, &allocation);

        y = allocation.height - y;
        release_point = BoardPoint3d(bd, x, y);
    } else
#endif
    {
        board_end_drag(board, bd);
        release_point = board_point(board, bd, x, y);
    }

    drag_time = gdk_event_get_time((GdkEvent *) event) - bd->click_time;
    if (!editing && release_point == bd->drag_point && drag_time < CLICK_TIME) {
        int dests[2] = { -1, -1 };
        if (bd->drag_colour == bd->turn) {
            /* Button 1 tries the left roll first.
             * other buttons try the right dice roll first */
            if (bd->drag_button == 1) {
                dests[0] = bd->drag_point - bd->diceRoll[0] * bd->drag_colour;
                dests[1] = bd->drag_point - bd->diceRoll[1] * bd->drag_colour;
            } else {
                dests[1] = bd->drag_point - bd->diceRoll[0] * bd->drag_colour;
                dests[0] = bd->drag_point - bd->diceRoll[1] * bd->drag_colour;
            }
        }
        legal_dest_points(bd, bd->iTargetHelpPoints);

        for (i = 0; i < 2; ++i) {
            int dest = dests[i];
            if ((dest <= 0) || (dest >= 25))
                /* bearing off */
                dest = bd->drag_colour > 0 ? 26 : 27;

            for (j = 0; j < 4; j++) {
                if (bd->iTargetHelpPoints[j] < 0)
                    continue;
                if (dest == bd->iTargetHelpPoints[j]) {
                    legal_point = dest;
                    goto move_chequer;
                }
            }
        }
    }
    /* if we haven't found a legal move yet we parse the release point
     * to place_chequer_or revert. That is either an illegal move or a
     * drag n' drop */
    if (legal_point < 0)
        legal_point = release_point;

  move_chequer:
    if (place_chequer_or_revert(bd, legal_point)) {
        playSound(SOUND_CHEQUER);
        /* a checker really moved: keep the board from before it, so Undo can take just this move back */
        if (!editing)
            board_undo_push(bd, bd->preDrag);
    } else {
        if (release_point >= 0)
            board_invalidate_point(bd, release_point);
        board_beep(bd);
    }

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        /* Update 3d Display */
        updatePieceOccPos(bd, bd->bd3d);
        gtk_widget_queue_draw(board);
    } else
#endif
    {
        /* undo drag target help */
        if (fGUIDragTargetHelp && bd->DragTargetHelp) {
            for (i = 0; i <= 3; ++i) {
                if (bd->iTargetHelpPoints[i] != -1)
                    board_invalidate_point(bd, bd->iTargetHelpPoints[i]);
            }
        }
    }
    bd->DragTargetHelp = 0;
    bd->drag_point = -1;

#if !GTK_CHECK_VERSION(3,0,0)
    gtk_widget_queue_draw(bd->drawing_area);
#endif

    return TRUE;
}
#endif

#if GTK_CHECK_VERSION(4,0,0)
extern void
board_motion_notify(
    GtkEventControllerMotion *controller, double x, double y,
    BoardData *bd)
{
    // TODO
    GtkWidget *board;

    board = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(controller));

    board_drag(board, bd, (int)x, (int)y);
}
#else
extern gboolean
board_motion_notify(GtkWidget * board, GdkEventMotion * event, BoardData * bd)
{
    int x = (int) event->x;
    int y = (int) event->y;
    int editing = ToolbarIsEditing(pwToolbar);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    if (ed.active)
        return edit_motion(board, bd, event);   /* moving the pointer alone changes nothing */
#endif
#if GTK_CHECK_VERSION(3,0,0)
    board_action_hover(bd, x, y);
#endif

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {        /* Reverse screen y coords for openGL */
        GtkAllocation allocation;
        gtk_widget_get_allocation(board, &allocation);

        y = allocation.height - y;
    }
#endif

    if (bd->drag_point < 0)
        return TRUE;

    board_drag(board, bd, x, y);

    if (fGUIDragTargetHelp && !bd->DragTargetHelp && !editing) {        /* Decide if drag targets should be shown (shown after small pause) */
        if ((ap[bd->drag_colour == -1 ? 0 : 1].pt == PLAYER_HUMAN)      /* not for computer turn */
            &&gdk_event_get_time((GdkEvent *) event) - bd->click_time > HINT_TIME) {
            bd->DragTargetHelp = legal_dest_points(bd, bd->iTargetHelpPoints);
            gtk_widget_queue_draw(bd->drawing_area);
        }
    }

    return TRUE;
}
#endif

static void UpdateCrawfordToggle(GtkWidget * pw, BoardData * bd);
static GtkWidget *pwMatchPoints = NULL;        /* "points" under the match length (match card) */
static void board_set_crawford(GtkWidget * pw, BoardData * bd); /* recursion
                                                                 */
static void board_set_jacoby(GtkWidget * pw, BoardData * bd);
static void match_change_val(GtkWidget * pw, BoardData * bd);

static void
score_changed(const GtkAdjustment * const adj, BoardData * bd)
{

    gchar buf[32];
    int nMatchLen = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->match)));

    if ((bd->match_to != nMatchLen) && (adj == bd->amatch)) {
        /* reset limits for scores if match length is changed */
        gdouble upper = (gdouble) ((nMatchLen == 0) ? 32767 : nMatchLen - 1);
        gtk_adjustment_set_upper(bd->ascore0, upper);
        gtk_adjustment_set_upper(bd->ascore1, upper);
    }

#if !GTK_CHECK_VERSION(3,18,0)
    gtk_adjustment_changed(bd->ascore0);
    gtk_adjustment_changed(bd->ascore1);
#endif

    if (nMatchLen) {

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
        /* player cards: only the score, no "(n-away)" text (the match length is on the match card) */
        sprintf(buf, "%d", bd->score_opponent);
        gtk_label_set_text(GTK_LABEL(bd->lscore0), buf);
        sprintf(buf, "%d", bd->score);
        gtk_label_set_text(GTK_LABEL(bd->lscore1), buf);
#else
        if (bd->score_opponent >= nMatchLen)
            sprintf(buf, _("%d (won match)"), bd->score_opponent);
        else
            sprintf(buf, _("%d (%d-away)"), bd->score_opponent, nMatchLen - bd->score_opponent);
        gtk_label_set_text(GTK_LABEL(bd->lscore0), buf);

        if (bd->score >= nMatchLen)
            sprintf(buf, _("%d (won match)"), bd->score);
        else
            sprintf(buf, _("%d (%d-away)"), bd->score, nMatchLen - bd->score);
        gtk_label_set_text(GTK_LABEL(bd->lscore1), buf);
#endif

    } else {

        /* money game */

        sprintf(buf, "%d", bd->score_opponent);
        gtk_label_set_text(GTK_LABEL(bd->lscore0), buf);
        sprintf(buf, "%d", bd->score);
        gtk_label_set_text(GTK_LABEL(bd->lscore1), buf);

    }
    UpdateCrawfordToggle(NULL, bd);

}

extern void
RollDice2d(BoardData * bd)
{
    int x, y, cx, cy;
    int ns = bd->rd->nSize > 0 ? bd->rd->nSize : 1;
    int hAlloc = BOARD_HEIGHT * ns, fontpx, hButton, yBase, iAttempt;

    /* Shark: the original GNU placement (the two dice scattered a little, so they look staggered, and the pip
     * orientation of 2, 3 and 6 follows the parity of x_dice, see render.c) in the right half of the board, but
     * always ABOVE the Confirm / Roll button: the lower edge of a die is never lower than the top of that button
     * (buttons are centred vertically, see board_draw_actions).  Same for every dice mode and every roll. */
    if (bd->drawing_area && gtk_widget_get_allocated_height(bd->drawing_area) > 1)
        hAlloc = gtk_widget_get_allocated_height(bd->drawing_area);
    fontpx = MAX(15, 2 * ns);
    hButton = fontpx * 5 / 2;
    yBase = ((hAlloc - hButton) / 2) / ns - DIE_HEIGHT;   /* lowest allowed top of a die, in board units */
    if (yBase < 4)
        yBase = 4;

    for (iAttempt = 0; iAttempt < 0x80; iAttempt++) {
        int iPoint, fHit = 0;

        bd->x_dice[0] = RAND % (3 * DIE_WIDTH) + BEAROFF_WIDTH + 1;
        bd->x_dice[1] = RAND % (6 * CHEQUER_WIDTH - 2 - bd->x_dice[0]) + bd->x_dice[0] + DIE_WIDTH + 1;
        /* the dice always land in the right half, whoever rolls; the colour still follows the player who rolls */
        bd->x_dice[0] += 6 * CHEQUER_WIDTH + BAR_WIDTH;
        bd->x_dice[1] += 6 * CHEQUER_WIDTH + BAR_WIDTH;
        bd->y_dice[0] = yBase - (int) (RAND % 4);
        bd->y_dice[1] = yBase - (int) (RAND % 4);

        if (bd->rd->nSize <= 0)
            break;
        for (iPoint = 1; iPoint <= 24 && !fHit; iPoint++)
            if (abs(bd->points[iPoint]) >= 5) {
                point_area(bd, iPoint, &x, &y, &cx, &cy);
                x /= bd->rd->nSize;
                y /= bd->rd->nSize;
                cx /= bd->rd->nSize;
                cy /= bd->rd->nSize;
                if (intersects(bd->x_dice[0], bd->y_dice[0], DIE_WIDTH, DIE_HEIGHT, x, y, cx, cy) ||
                    intersects(bd->x_dice[1], bd->y_dice[1], DIE_WIDTH, DIE_HEIGHT, x, y, cx, cy))
                    fHit = 1;
            }
        if (!fHit)
            break;
    }
}


static void
SetCrawfordToggle(BoardData * bd)
{
    if (bd->crawford && (bd->crawford_game != gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->crawford)))) {
        /* Block handler to stop warning message in click handler */
        g_signal_handlers_block_by_func(G_OBJECT(bd->crawford), (gpointer) G_CALLBACK(board_set_crawford), bd);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->crawford), bd->crawford_game);
        g_signal_handlers_unblock_by_func(G_OBJECT(bd->crawford), (gpointer) G_CALLBACK(board_set_crawford), bd);
    }
}

static void
SetJacobyToggle(BoardData * bd)
{
    if (bd->jacoby && (bd->jacoby_flag != gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->jacoby)))) {
        /* Block handler to stop warning message in click handler */
        g_signal_handlers_block_by_func(G_OBJECT(bd->jacoby), (gpointer) G_CALLBACK(board_set_jacoby), bd);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->jacoby), bd->jacoby_flag);
        g_signal_handlers_unblock_by_func(G_OBJECT(bd->jacoby), (gpointer) G_CALLBACK(board_set_jacoby), bd);
    }
}


static int
board_text_to_setting(gchar ** board_text, gint * failed)
{
    if (*failed)
        return 0;

    if (*(*board_text)++ != ':') {
        *failed = 1;
        return 0;
    }
    return (int) strtol(*board_text, (char **) board_text, 10);
}

static gint
board_set(Board * board, gchar * board_text, const gint resigned, const gint cube_use)
{

    BoardData *bd = board->board_data;
    gchar *dest, buf[32];
    gint i, *pn, **ppn;
    gint old_board[28];
    unsigned int old_cube;
    int old_doubled, old_crawford, old_xCube, old_yCube, editing;
    int old_resigned;
    int old_xResign, old_yResign;
    int old_turn;
    int old_diceShown;
    int old_jacoby;
    int redrawNeeded = 0;
    gint failed = 0;

    int *match_settings[3];
    unsigned int old_dice[2];

    match_settings[0] = &bd->match_to;
    match_settings[1] = &bd->score;
    match_settings[2] = &bd->score_opponent;

    old_dice[0] = bd->diceRoll[0];
    old_dice[1] = bd->diceRoll[1];
    old_diceShown = bd->diceShown;
    old_turn = bd->turn;

    editing = bd->playing && ToolbarIsEditing(pwToolbar);

    if (!board_text)
        return -1;

    if (strncmp(board_text, "board:", 6))
        return -1;

    board_text += 6;

    for (dest = bd->name, i = 31; i && *board_text && *board_text != ':'; i--)
        *dest++ = *board_text++;

    *dest = 0;

    board_text++;

    for (dest = bd->name_opponent, i = 31; i && *board_text && *board_text != ':'; i--)
        *dest++ = *board_text++;

    *dest = 0;

    for (i = 3, ppn = match_settings; i--;) {
        **ppn++ = board_text_to_setting(&board_text, &failed);
    }
    if (failed)
        return -1;

    for (i = 0, pn = bd->points; i < 26; i++) {
        old_board[i] = *pn;
        *pn++ = board_text_to_setting(&board_text, &failed);
    }
    if (failed)
        return -1;

    old_board[26] = bd->points[26];
    old_board[27] = bd->points[27];

    old_cube = bd->cube;
    old_doubled = bd->doubled;
    old_crawford = bd->crawford_game;
    old_jacoby = bd->jacoby_flag;
    old_resigned = bd->resigned;

    CubePosition(bd->crawford_game, bd->cube_use, bd->doubled, bd->cube_owner, fClockwise, &old_xCube, &old_yCube,
                 NULL);

    resign_position(bd, &old_xResign, &old_yResign, NULL);
    bd->resigned = resigned;

    bd->turn = board_text_to_setting(&board_text, &failed);
    bd->diceRoll[0] = board_text_to_setting(&board_text, &failed);
    bd->diceRoll[1] = board_text_to_setting(&board_text, &failed);
    board_text_to_setting(&board_text, &failed);
    board_text_to_setting(&board_text, &failed);
    bd->cube = board_text_to_setting(&board_text, &failed);
    bd->can_double = board_text_to_setting(&board_text, &failed);
    bd->opponent_can_double = board_text_to_setting(&board_text, &failed);
    bd->doubled = board_text_to_setting(&board_text, &failed);
    bd->colour = board_text_to_setting(&board_text, &failed);
    bd->direction = board_text_to_setting(&board_text, &failed);
    bd->home = board_text_to_setting(&board_text, &failed);
    bd->bar = board_text_to_setting(&board_text, &failed);
    bd->off = board_text_to_setting(&board_text, &failed);
    bd->off_opponent = board_text_to_setting(&board_text, &failed);
    bd->on_bar = board_text_to_setting(&board_text, &failed);
    bd->on_bar_opponent = board_text_to_setting(&board_text, &failed);
    bd->to_move = board_text_to_setting(&board_text, &failed);
    bd->forced = board_text_to_setting(&board_text, &failed);
    board_text_to_setting(&board_text, &failed);        /* skip fPostCrawford */
    bd->crawford_game = !board_text_to_setting(&board_text, &failed);
    bd->jacoby_flag = ms.fJacoby;
    if (failed)
        return -1;

    if (bd->colour < 0)
        bd->off = -bd->off;
    else
        bd->off_opponent = -bd->off_opponent;

    if (bd->direction < 0) {
        bd->points[26] = bd->off;
        bd->points[27] = bd->off_opponent;
    } else {
        bd->points[26] = bd->off_opponent;
        bd->points[27] = bd->off;
    }

    /* calculate number of chequers */

    bd->nchequers = 0;
    for (i = 0; i < 28; ++i)
        if (bd->points[i] > 0)
            bd->nchequers += bd->points[i];

    if (!editing) {
        editable_set_text_compat(GTK_ENTRY(bd->name0), bd->name_opponent);
        editable_set_text_compat(GTK_ENTRY(bd->name1), bd->name);
        gtk_label_set_text(GTK_LABEL(bd->lname0), bd->name_opponent);
        gtk_label_set_text(GTK_LABEL(bd->lname1), bd->name);
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
        board_update_pictures(bd);
#endif

        if (bd->match_to) {
            sprintf(buf, "%d", bd->match_to);
            gtk_label_set_text(GTK_LABEL(bd->lmatch), buf);
        } else {
            gtk_label_set_text(GTK_LABEL(bd->lmatch), _("unlimited"));
        }
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
        /* a word ("unlimited") is shown smaller than a number, and has no "points" under it */
        if (bd->match_to)
            gtk_style_context_remove_class(gtk_widget_get_style_context(bd->lmatch), "gnubg-matchnum-small");
        else
            gtk_style_context_add_class(gtk_widget_get_style_context(bd->lmatch), "gnubg-matchnum-small");
        if (pwMatchPoints)
            gtk_widget_set_visible(pwMatchPoints, bd->match_to != 0);
#endif
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(bd->score0), bd->score_opponent);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(bd->score1), bd->score);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(bd->match), bd->match_to);

        score_changed(NULL, bd);
        /*        gtk_adjustment_value_changed ( GTK_ADJUSTMENT ( bd->amatch ) ); */

        if (bd->crawford) {
            gtk_widget_set_sensitive(bd->crawford, FALSE);
        }
        if (bd->jacoby) {
            gtk_widget_set_sensitive(bd->jacoby, FALSE);
        }

        read_board(bd, bd->old_board);
        update_pipcount(bd, (ConstTanBoard) bd->old_board);
    }

    update_gnubg_id(bd, (ConstTanBoard) bd->old_board);
    update_move(bd);

    if (fGUIHighDieFirst) {
        if (bd->diceRoll[0] < bd->diceRoll[1])
            swap_us(bd->diceRoll, bd->diceRoll + 1);
    } else {                    /* shuffle them in case they were ordered */
        if (RAND % 2)
            swap_us(bd->diceRoll, bd->diceRoll + 1);
    }

    /* Going back before a roll hides the dice but keeps their values (shaken values below the board); coming forward to
     * the same roll then finds the same values, so no change is seen and the dice would stay hidden (x_dice < 0). */
    if (bd->diceRoll[0] != old_dice[0] ||
        bd->diceRoll[1] != old_dice[1] || (bd->diceRoll[0] > 0 && old_diceShown == DICE_BELOW_BOARD) || (editing && !ed.active)
#if defined(USE_BOARD3D)
        || (bd->diceRoll[0] > 0 && bd->x_dice[0] < 0 && display_is_2d(bd->rd))
#else
        || (bd->diceRoll[0] > 0 && bd->x_dice[0] < 0)
#endif
        ) {
        redrawNeeded = 1;

        if (bd->x_dice[0] > 0
#if defined(USE_BOARD3D)
            && display_is_2d(bd->rd)
#endif
            ) {
            /* dice were visible before; now they're not */
            int ax[2];
            ax[0] = bd->x_dice[0];
            ax[1] = bd->x_dice[1];
            bd->x_dice[0] = bd->x_dice[1] = -DIE_WIDTH - 3;
            if (bd->rd->nSize > 0) {
                board_invalidate_rect(bd->drawing_area,
                                      ax[0] * bd->rd->nSize,
                                      bd->y_dice[0] * bd->rd->nSize,
                                      DIE_WIDTH * bd->rd->nSize, DIE_HEIGHT * bd->rd->nSize, bd);
                board_invalidate_rect(bd->drawing_area, ax[1] * bd->rd->nSize,
                                      bd->y_dice[1] * bd->rd->nSize, DIE_WIDTH * bd->rd->nSize,
                                      DIE_HEIGHT * bd->rd->nSize, bd);
            }
        }

        if (bd->diceRoll[0] == 0) {     /* Dice not on board */
            bd->x_dice[0] = bd->x_dice[1] = -DIE_WIDTH - 3;

            if ((bd->diceRoll[0] == 0 && old_dice[0] > 0) && (bd->diceRoll[1] == 0 && old_dice[1] > 0)) {
                bd->diceShown = DICE_BELOW_BOARD;
                /* Keep showing shaken values */
                bd->diceRoll[0] = old_dice[0];
                bd->diceRoll[1] = old_dice[1];
            } else
                bd->diceShown = DICE_NOT_SHOWN;
        } else {
#if defined(USE_BOARD3D)
            if (display_is_3d(bd->rd)) {
                /* Has been shaken, so roll dice */
                if (bd->diceShown == DICE_ROLLING) {
                    bd->diceShown = DICE_ON_BOARD;
                    RollDice3d(bd, bd->bd3d, bd->rd);
                    redrawNeeded = 0;
                } else {        /* Move dice to new position */
                    setDicePos(bd, bd->bd3d);
                }
            } else
#endif
            {
                RollDice2d(bd);
            }
            bd->diceShown = DICE_ON_BOARD;
        }
    }

    /* DiceRolled() (play.c) marks the dice as "rolling" and asks for a board update; while the output is off (the
     * match is being set up, see PlayLaunch) that update does not happen, and the mark stays.  With no dice on the
     * board it is stale: left alone, the toolbar logic takes it for "the dice are being thrown" and shows neither the
     * Roll nor the Double button. */
    if (bd->diceRoll[0] == 0 && bd->diceShown == DICE_ROLLING)
        bd->diceShown = DICE_NOT_SHOWN;

    if (bd->diceShown == DICE_ON_BOARD) {
        GenerateMoves(&bd->move_list, (ConstTanBoard) bd->old_board, bd->diceRoll[0], bd->diceRoll[1], TRUE);

        /* bd->move_list contains pointers to static data, so we need to
         * copy the actual moves into private storage. */
        g_free(bd->all_moves);
        bd->all_moves = g_malloc(bd->move_list.cMoves * sizeof(move));
        bd->move_list.amMoves = memcpy(bd->all_moves, bd->move_list.amMoves, bd->move_list.cMoves * sizeof(move));
        bd->valid_move = NULL;
    }

    if (bd->rd->nSize == 0)
        return 0;

    if (bd->turn != old_turn) {
#if defined(USE_BOARD3D)
        if (display_is_3d(bd->rd)) {
            /* Make sure flag shadow is correct if players are swapped when resigned */
            if (bd->resigned)
                updateFlagOccPos(bd, bd->bd3d);
        }
#endif
        redrawNeeded = 1;
    }

    if (bd->doubled != old_doubled ||
        bd->cube != old_cube ||
        bd->cube_owner != bd->opponent_can_double - bd->can_double ||
        cube_use != bd->cube_use || bd->crawford_game != old_crawford || bd->jacoby_flag != old_jacoby) {
        int xCube, yCube;
        redrawNeeded = 1;

        bd->cube_owner = bd->opponent_can_double - bd->can_double;
        bd->cube_use = cube_use;

#if defined(USE_BOARD3D)
        if (display_is_3d(bd->rd)) {
            RecalcViewingVolume(bd);    /* Cube may be out of top of screen */
        } else
#endif
        {
            /* erase old cube */
            board_invalidate_rect(bd->drawing_area, old_xCube * bd->rd->nSize,
                                  old_yCube * bd->rd->nSize, 8 * bd->rd->nSize, 8 * bd->rd->nSize, bd);

            CubePosition(bd->crawford_game, bd->cube_use, bd->doubled, bd->cube_owner, fClockwise, &xCube, &yCube,
                         NULL);
            /* draw new cube */
            board_invalidate_rect(bd->drawing_area, xCube * bd->rd->nSize,
                                  yCube * bd->rd->nSize, 8 * bd->rd->nSize, 8 * bd->rd->nSize, bd);
        }
    }

    if (bd->resigned != old_resigned) {
        int xResign, yResign;

        redrawNeeded = 1;
        /* erase old resign */
        board_invalidate_rect(bd->drawing_area,
                              old_xResign * bd->rd->nSize,
                              old_yResign * bd->rd->nSize, 8 * bd->rd->nSize, 8 * bd->rd->nSize, bd);

        resign_position(bd, &xResign, &yResign, NULL);
        /* draw new resign */
        board_invalidate_rect(bd->drawing_area,
                              xResign * bd->rd->nSize,
                              yResign * bd->rd->nSize, 8 * bd->rd->nSize, 8 * bd->rd->nSize, bd);
#if defined(USE_BOARD3D)
        if (display_is_3d(bd->rd))
            ShowFlag3d(bd, bd->bd3d, bd->rd);
#endif
    }

    if (fClockwise != bd->rd->fClockwise) {
        /* This is complete overkill, but we need to recalculate the
         * board pixmap if the points are numbered and the direction
         * changes. */
        board_free_pixmaps(bd);
        bd->rd->fClockwise = fClockwise;
        board_create_pixmaps(pwBoard, bd);
        gtk_widget_queue_draw(bd->drawing_area);

        ToolbarSetClockwise(pwToolbar, fClockwise);

        return 0;
    }
#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        if (redrawNeeded)
            DrawScene3d(bd->bd3d);
    } else
#endif
    {
        for (i = 0; i < 28; i++)
            if (bd->points[i] != old_board[i]) {
                board_invalidate_point(bd, i);
            }

        if (redrawNeeded) {
            board_invalidate_dice(bd);
            board_invalidate_labels(bd);
            board_invalidate_cube(bd);
            board_invalidate_resign(bd);
            board_invalidate_arrow(bd);
        }
    }

    return 0;
}

unsigned int
convert_point(int i, int player)
{

    if (player)
        return (i < 0) ? 26 : i + 1;
    else
        return (i < 0) ? 27 : 24 - i;
}


static gint
board_blink_timeout(gpointer p)
{
    Board *board = p;
    BoardData *pbd = board->board_data;
    int src, dest, src_cheq = 0, dest_cheq = 0, colour;
    static int blink_move, blink_count;

    if (blink_move >= 8 || animate_move_list[blink_move] < 0 || MT_SafeGet(&fInterrupt)) {
        blink_move = 0;
        animation_finished = TRUE;
        return FALSE;
    }

    src = convert_point(animate_move_list[blink_move], animate_player);
    dest = convert_point(animate_move_list[blink_move + 1], animate_player);
    colour = animate_player ? 1 : -1;

    if (!(blink_count & 1)) {
        src_cheq = pbd->points[src];
        dest_cheq = pbd->points[dest];

        if (pbd->points[dest] == -colour) {
            pbd->points[dest] = 0;

            if (blink_count == 4) {
                pbd->points[animate_player ? 0 : 25] -= colour;
                board_invalidate_point(pbd, animate_player ? 0 : 25);
            }
        }

        pbd->points[src] -= colour;
        pbd->points[dest] += colour;
    }

    board_invalidate_point(pbd, src);
    board_invalidate_point(pbd, dest);

    if (!(blink_count & 1) && blink_count < 4) {
        pbd->points[src] = src_cheq;
        pbd->points[dest] = dest_cheq;
    }

    if (blink_count++ >= 4) {
        blink_count = 0;
        blink_move += 2;
    }

#if !GTK_CHECK_VERSION(3,22,0)
    gdk_window_process_updates(gtk_widget_get_window(pbd->drawing_area), FALSE);
#endif

    return TRUE;
}

static gint
board_slide_timeout(gpointer p)
{
    Board *board = p;
    BoardData *bd = board->board_data;
    int src, dest, colour;
    static int slide_move, slide_phase, x, y, x_mid, x_dest, y_dest, y_lift;

    if (bd->drag_point >= 0 && MT_SafeGet(&fInterrupt)) {
        board_end_drag(bd->drawing_area, bd);
        bd->drag_point = -1;
    }

    if (slide_move >= 8 || animate_move_list[slide_move] < 0 || MT_SafeGet(&fInterrupt)) {
        slide_move = slide_phase = 0;
        animation_finished = TRUE;
        return FALSE;
    }

    src = convert_point(animate_move_list[slide_move], animate_player);
    dest = convert_point(animate_move_list[slide_move + 1], animate_player);
    colour = animate_player ? 1 : -1;

    switch (slide_phase) {
    case 0:
#define SLIDE_BOTTOM (BOARD_HEIGHT / 2 - 3 * CHEQUER_HEIGHT)
#define SLIDE_MIDDLE (BOARD_HEIGHT / 2)
#define SLIDE_TOP    (SLIDE_MIDDLE + 3 * CHEQUER_HEIGHT)

        /* start slide */
        chequer_position(src, abs(bd->points[src]), &x, &y);
        x += (CHEQUER_WIDTH / 2);
        y += (CHEQUER_HEIGHT / 2);
        if (y < SLIDE_BOTTOM)
            y_lift = SLIDE_BOTTOM;
        else if (y < SLIDE_MIDDLE)
            y_lift = y + CHEQUER_HEIGHT / 2;
        else if (y > SLIDE_TOP)
            y_lift = SLIDE_TOP;
        else
            y_lift = y - CHEQUER_HEIGHT / 2;
        chequer_position(dest, abs(bd->points[dest]) + 1, &x_dest, &y_dest);
        x_dest += CHEQUER_WIDTH / 2;
        y_dest += CHEQUER_HEIGHT / 2;
        x_mid = (x + x_dest) >> 1;
        board_start_drag(bd->drawing_area, bd, src, x * bd->rd->nSize, y * bd->rd->nSize);
        slide_phase++;
        /* fall through */
    case 1:
        /* lift */
        if (y < SLIDE_MIDDLE && y < y_lift) {
            y += 2;
            break;
        } else if (y > SLIDE_MIDDLE && y > y_lift) {
            y -= 2;
            break;
        } else
            slide_phase++;
        /* fall through */
    case 2:
        /* to mid point */
        if (y > SLIDE_MIDDLE)
            y--;
        else if (y < SLIDE_MIDDLE)
            y++;

        if (x > x_mid + 2) {
            x -= CHEQUER_WIDTH / 2;
            break;
        } else if (x < x_mid - 2) {
            x += CHEQUER_WIDTH / 2;
            break;
        } else
            slide_phase++;
        /* fall through */
    case 3:
        /* from mid point */
        if (y > y_dest + 1)
            y -= 2;
        else if (y < y_dest - 1)
            y += 2;

        if (x < x_dest - 2) {
            x += CHEQUER_WIDTH / 2;
            break;
        } else if (x > x_dest + 2) {
            x -= CHEQUER_WIDTH / 2;
            break;
        } else
            slide_phase++;
        /* fall through */
    case 4:
        /* drop */
        if (y > y_dest + 2)
            y -= CHEQUER_HEIGHT / 2;
        else if (y < y_dest - 2)
            y += CHEQUER_HEIGHT / 2;
        else {
            board_end_drag(bd->drawing_area, bd);

            if (bd->points[dest] == -colour) {
                bd->points[dest] = 0;
                bd->points[animate_player ? 0 : 25] -= colour;
                board_invalidate_point(bd, animate_player ? 0 : 25);
            }

            bd->points[dest] += colour;
            board_invalidate_point(bd, dest);
            bd->drag_point = -1;
            slide_phase = 0;
            slide_move += 2;

#if !GTK_CHECK_VERSION(3,22,0)
            gdk_window_process_updates(gtk_widget_get_window(bd->drawing_area), FALSE);
#endif
            playSound(SOUND_CHEQUER);

            return TRUE;
        }
        break;

    default:
        g_assert_not_reached();
    }

    board_drag(bd->drawing_area, bd, x * bd->rd->nSize, y * bd->rd->nSize);

    return TRUE;
}

extern void
board_animate(Board * board, int move[8], int player)
{
    if (animGUI == ANIMATE_NONE || ms.fResigned) {
        return;
    }

    animate_move_list = move;
    animate_player = player;
    animation_finished = FALSE;

#if defined(USE_BOARD3D)
    {
        BoardData *bd = board->board_data;
        if (display_is_3d(bd->rd)) {
            AnimateMove3d(bd, bd->bd3d);
            return;
        }
    }
#endif

    if (animGUI == ANIMATE_BLINK)
        g_timeout_add(0x300 >> nGUIAnimSpeed, board_blink_timeout, board);
    else                        /* ANIMATE_SLIDE */
        g_timeout_add(0x100 >> nGUIAnimSpeed, board_slide_timeout, board);

    GTKSuspendInput();
    while (!animation_finished) {
#if GTK_CHECK_VERSION(4, 0, 0)
        g_main_context_iteration(NULL, FALSE);
#else
        gtk_main_iteration();
#endif
    }
    GTKResumeInput();
}

extern void
board_set_playing(Board * board, gboolean f)
{

    BoardData *bd = board->board_data;

    bd->playing = f;
}

static void board_update_actions(BoardData * bd, toolbarcontrol c);

static void
update_buttons(BoardData * bd)
{

    toolbarcontrol c;

    c = ToolbarUpdate(pwToolbar, &ms, bd->diceShown, bd->computer_turn, bd->playing);
    board_update_actions(bd, c);

    if (bd->rd->fDiceArea
#if defined(USE_BOARD3D)
        && (display_is_2d(bd->rd))
#endif
        ) {
        if (c == C_ROLLDOUBLE)
            widget_set_visible_compat(bd->dice_area);
        else
            gtk_widget_hide(bd->dice_area);

    }
}

extern gint
game_set(Board * board, TanBoard points, int roll,
         const gchar * name, const gchar * opp_name, gint matchto,
         gint score, gint opp_score, gint die0, gint die1, gint computer_turn, gint nchequers)
{
    gchar board_str[256];
    BoardData *bd = board->board_data;
    TanBoard old_points;

    /* While a position is edited the board is the editor's: nothing else may reset it (this was the "the board suddenly
     * resets" of the old edit mode).  The game is shown again, by ShowBoard(), when the editor is left. */
    if (ed.active)
        return 0;

    (void) old_points;
    memcpy(bd->old_board, points, sizeof(bd->old_board));
    bd->nUndo = 0;              /* the position was set again: no checker moves of a move in progress */

    FIBSBoard(board_str, points, roll, name, opp_name, matchto, score,
              opp_score, die0, die1, ms.nCube, ms.fCubeOwner, ms.fDoubled, ms.fTurn, ms.fCrawford, nchequers,
              ms.fPostCrawford);

    if (gtk_widget_get_realized(pwMain))
        board_set(board, board_str, ms.fResigned == -1 ? 0 : -bd->turn * ms.fResigned, ms.fCubeUse);

    /* FIXME update names, score, match length */
    if (bd->rd->nSize == 0)
        return 0;

    bd->computer_turn = computer_turn;

    if (die0) {
        if (fGUIHighDieFirst) {
            if (die0 < die1)
                swap(&die0, &die1);
        } else {                /* shuffle them in case they were ordered */
            if (RAND % 2)
                swap(&die0, &die1);
        }
    }

    update_buttons(bd);

#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        UpdateShadows(bd->bd3d);
        DrawScene3d(bd->bd3d);
    } else
#endif
    {
        if (fJustSwappedPlayers) {
            if (ms.anDice[0] > 0)
                RollDice2d(bd);
            gtk_widget_queue_draw(bd->drawing_area);
            fJustSwappedPlayers = FALSE;
        }
    }

    return 0;
}

int showingGray;

void
GrayScaleColC(unsigned char *pCols)
{
    float tmp[3];
    float gs;
    tmp[0] = pCols[0] + 128.0f;
    tmp[1] = pCols[1] + 128.0f;
    tmp[2] = pCols[2] + 128.0f;
    gs = ((tmp[0] + tmp[1] + tmp[2]) / 3.0f) * 2.0f;
    pCols[0] = (unsigned char) ((tmp[0] + gs) / 3.0f - 128.0f);
    pCols[1] = (unsigned char) ((tmp[1] + gs) / 3.0f - 128.0f);
    pCols[2] = (unsigned char) ((tmp[2] + gs) / 3.0f - 128.0f);
}

/* Create all of the size/colour-dependent pixmaps. */
extern void
board_create_pixmaps(GtkWidget * UNUSED(board), BoardData * bd)
{
    unsigned char auchBoard[BOARD_WIDTH * 3 * BOARD_HEIGHT * 3 * 3], auchChequers[2][CHEQUER_WIDTH * 3 * CHEQUER_HEIGHT * 3 * 4];
    unsigned short asRefract[2][CHEQUER_WIDTH * 3 * CHEQUER_HEIGHT * 3];
    int i, nSizeReal;
    int fgrayBoard = FALSE;

    unsigned char aanBoardColourTemp[4][4];
#if defined(USE_BOARD3D)
    float aarColourTemp[2][4];
    float arCubeColourTemp[4];
    float aarDiceColourTemp[2][4];
    float aarDiceDotColourTemp[2][4];

    int fdisp3d = FALSE;

    if (display_is_3d(bd->rd)) {
        int j;

        fdisp3d = TRUE;

        /* As settings currently separate, copy 3d colours so 2d dialog colours (small chequers, dice etc.) are correct */
        memcpy(aarColourTemp, bd->rd->aarColour, sizeof(bd->rd->aarColour));
        memcpy(aanBoardColourTemp[0], bd->rd->aanBoardColour[0], sizeof(bd->rd->aanBoardColour[0]));
        memcpy(arCubeColourTemp, bd->rd->arCubeColour, sizeof(bd->rd->arCubeColour));
        memcpy(aarDiceColourTemp, bd->rd->aarDiceColour, sizeof(bd->rd->aarDiceColour));
        memcpy(aarDiceDotColourTemp, bd->rd->aarDiceDotColour, sizeof(bd->rd->aarDiceDotColour));

        for (j = 0; j < 4; j++) {
            bd->rd->aanBoardColour[0][j] = (unsigned char) (bd->rd->BaseMat.ambientColour[j] * 0xff);
            bd->rd->arCubeColour[j] = bd->rd->CubeMat.ambientColour[j];

            for (i = 0; i < 2; i++) {
                bd->rd->aarColour[i][j] = bd->rd->ChequerMat[i].ambientColour[j];
                bd->rd->aarDiceColour[i][j] = bd->rd->DiceMat[i].ambientColour[j];
                bd->rd->aarDiceDotColour[i][j] = bd->rd->DiceDotMat[i].ambientColour[j];
            }
        }
    } else
#endif
    {
        if (bd->grayBoard) {
            showingGray = bd->grayBoard;
            fgrayBoard = TRUE;

            memcpy(aanBoardColourTemp, bd->rd->aanBoardColour, sizeof(bd->rd->aanBoardColour));
            for (i = 0; i < 4; i++)
                GrayScaleColC(bd->rd->aanBoardColour[i]);
        }
    }
    RenderImages(bd->rd, &bd->ri);
    nSizeReal = bd->rd->nSize;
    bd->rd->nSize = 3;
    RenderBoard(bd->rd, auchBoard, BOARD_WIDTH * 3);
    RenderChequers(bd->rd, auchChequers[0], auchChequers[1], asRefract[0], asRefract[1], CHEQUER_WIDTH * 3 * 4);
    bd->rd->nSize = nSizeReal;

    for (i = 0; i < 2; i++) {
        cairo_t *cr;
        unsigned char auch[20 * 20 * 3];

        CopyArea(auch, 20 * 3, auchBoard + 3 * 3 * BOARD_WIDTH * 3 + 3 * 3 * 3, BOARD_WIDTH * 3 * 3, 10, 10);
        CopyArea(auch + 10 * 3, 20 * 3, auchBoard + 3 * 3 * BOARD_WIDTH * 3 + 3 * 3 * 3, BOARD_WIDTH * 3 * 3, 10, 10);
        CopyArea(auch + 10 * 3 * 20, 20 * 3,
                 auchBoard + 3 * 3 * BOARD_WIDTH * 3 + 3 * 3 * 3, BOARD_WIDTH * 3 * 3, 10, 10);
        CopyArea(auch + 10 * 3 + 10 * 3 * 20, 20 * 3,
                 auchBoard + 3 * 3 * BOARD_WIDTH * 3 + 3 * 3 * 3, BOARD_WIDTH * 3 * 3, 10, 10);

        RefractBlend(auch + 20 * 3 + 3, 20 * 3,
                     auchBoard + 3 * 3 * BOARD_WIDTH * 3 + 3 * 3 * 3,
                     BOARD_WIDTH * 3 * 3,
                     auchChequers[i], CHEQUER_WIDTH * 3 * 4,
                     asRefract[i], CHEQUER_WIDTH * 3, CHEQUER_WIDTH * 3, CHEQUER_HEIGHT * 3);

        cr = gtk_locdef_cairo_create_from_surface(bd->appmKey[i]);

        /* background */

#if GTK_CHECK_VERSION(3,0,0)
        GtkStyleContext *context = gtk_widget_get_style_context(bd->table);
        GdkRGBA color;

        gtk_style_context_lookup_color(context, "theme_bg_color", &color);
        cairo_set_source_rgba(cr, color.red, color.green, color.blue, color.alpha);
#else
        GtkStyle *style = gtk_widget_get_style(bd->table);
        GdkColor color = style->bg[GTK_STATE_NORMAL];

        cairo_set_source_rgba(cr, (double)color.red/65536, (double)color.green/65536, (double)color.blue/65536, 1);
#endif
        cairo_paint(cr);

        /* chequer */

        draw_rgb_image_radial_clip(cr, auch, 0, 0, 20, 20, 10);

        cairo_destroy(cr);
    }
#if defined(USE_BOARD3D)
    if (fdisp3d) {              /* Restore 2d colours */
        g_assert(display_is_3d(bd->rd));
        memcpy(bd->rd->aarColour, aarColourTemp, sizeof(bd->rd->aarColour));
        memcpy(bd->rd->aanBoardColour[0], aanBoardColourTemp[0], sizeof(bd->rd->aanBoardColour[0]));
        memcpy(bd->rd->arCubeColour, arCubeColourTemp, sizeof(bd->rd->arCubeColour));
        memcpy(bd->rd->aarDiceColour, aarDiceColourTemp, sizeof(bd->rd->aarDiceColour));
        memcpy(bd->rd->aarDiceDotColour, aarDiceDotColourTemp, sizeof(bd->rd->aarDiceDotColour));
    } else
#endif
    {
        if (fgrayBoard) {
            g_assert(bd->grayBoard);
            showingGray = FALSE;
            memcpy(bd->rd->aanBoardColour, aanBoardColourTemp, sizeof(bd->rd->aanBoardColour));
        }
    }
}

extern void
board_free_pixmaps(BoardData * bd)
{

    FreeImages(&bd->ri);
}

#if defined(USE_BOARD3D)

extern void
DisplayCorrectBoardType(BoardData * bd, BoardData3d * UNUSED(bd3d), renderdata * UNUSED(prd))
{
    if (display_is_3d(bd->rd)) {
        gtk_widget_hide(bd->drawing_area);
        gtk_widget_show(GetDrawingArea3d(bd->bd3d));
        DrawScene3d(bd->bd3d);
        updateHingeOccPos(bd->bd3d, bd->rd->fHinges3d);
#if GTK_CHECK_VERSION(3,16,0)
        gtk_gl_area_queue_render(GTK_GL_AREA(bd->bd3d->drawing_area3d));
#endif
    } else {
        if (widget3dValid)
            gtk_widget_hide(GetDrawingArea3d(bd->bd3d));
        gtk_widget_show(bd->drawing_area);
        gtk_widget_queue_draw(bd->drawing_area);
    }
}
#endif

#if GTK_CHECK_VERSION(4, 0, 0)
static void
board_size_allocate(GtkWidget *board, int width, int height, int baseline)
#else
static void
board_size_allocate(GtkWidget * board, GtkAllocation * allocation)
#endif
{

    BoardData *bd = BOARD(board)->board_data;
    guint old_size = bd->rd->nSize, new_size;
    GtkAllocation child_allocation;
    GtkRequisition requisition;
    gint fullX = 0, fullW = 0;  /* allocation of the whole board widget (cards + board), before the cards are cut off */

#if GTK_CHECK_VERSION(4,0,0)
    GTK_WIDGET_CLASS(board_parent_class)->size_allocate(
        board, width, height, baseline);
#elif GTK_CHECK_VERSION(3,0,0)
    GTK_WIDGET_CLASS(board_parent_class)->size_allocate(board, allocation);
#endif
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_widget_set_allocation(board, allocation);
#endif

    /* position ID, match ID: just below toolbar */

    if (bd->rd->fShowGameInfo) {
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
        {
            /* the big card pictures use the height that is left after the three cards' texts */
            /* two player cards (picture + 78 px) and the match card (70 % of one) plus gaps: 2.7 pictures + 281 px */
            gint want = CLAMP(((allocation->height - 281) * 10 / 27) & ~7, 64, 176);

            if (want != bd->picSize && !idPicSize) {
                bd->picSize = want;
                idPicSize = g_idle_add(board_pic_size_idle, bd);
            }
        }
#endif
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_get_preferred_size(bd->table, &requisition, NULL);
#else
        gtk_widget_get_child_requisition(bd->table, &requisition);
#endif

#if GTK_CHECK_VERSION(4,0,0)
        child_allocation.height = height;
        child_allocation.width = width;
#elif GTK_CHECK_VERSION(3,0,0)
        /* the player cards are a column on the left, the board gets the rest */
        child_allocation.x = allocation->x;
        child_allocation.y = allocation->y;
        child_allocation.width = requisition.width;
        child_allocation.height = allocation->height;
        fullX = allocation->x;
        fullW = allocation->width;
        allocation->x += requisition.width;
        allocation->width -= requisition.width;
#else
        allocation->height -= requisition.height;
        child_allocation.x = allocation->x;
        child_allocation.y = allocation->y + allocation->height;
        child_allocation.width = allocation->width;
        child_allocation.height = requisition.height;
#endif

#if GTK_CHECK_VERSION(4,0,0)
        gtk_widget_size_allocate(bd->table, &child_allocation, -1);
#else
        gtk_widget_size_allocate(bd->table, &child_allocation);
#endif
    }

#if !GTK_CHECK_VERSION(4,0,0)
    /* ensure there is room for the dice area or the move, whichever is
     * bigger */
    if (bd->rd->fDiceArea
#if defined(USE_BOARD3D)
        && (display_is_2d(bd->rd))
#endif
        ) {
        new_size = MIN(allocation->width / BOARD_WIDTH, (allocation->height - 2) / (BOARD_HEIGHT + DIE_HEIGHT));
        /* FIXME: is 89 correct? */

        /* subtract pixels used */
        allocation->height -= new_size * DIE_HEIGHT + 2;
    } else {
        /* analysis layout: keep a strip free above and below the board for Analyze / Game Review */
        new_size = MIN(allocation->width / BOARD_WIDTH,
                       (allocation->height - 2 - (GTKInReviewMode() && !ed.active ? 112 : 0)) / BOARD_HEIGHT);
    }
#endif

    /* If the window manager honours our minimum size this won't happen, but... */
    if (new_size < 1)
        new_size = 1;

    if ((bd->rd->nSize = new_size) != old_size && gtk_widget_get_realized(board)) {
        board_free_pixmaps(bd);
        board_create_pixmaps(board, bd);
    }
#if defined(USE_BOARD3D)
    child_allocation.width = allocation->width;
    child_allocation.height = allocation->height;
    child_allocation.x = allocation->x;
    child_allocation.y = allocation->y;
    if (widget3dValid) {
#if GTK_CHECK_VERSION(4,0,0)
        gtk_widget_size_allocate(GetDrawingArea3d(bd->bd3d), &child_allocation, -1);
#else
        gtk_widget_size_allocate(GetDrawingArea3d(bd->bd3d), &child_allocation);
#endif
    }
#endif

    child_allocation.width = BOARD_WIDTH * bd->rd->nSize;
    child_allocation.height = BOARD_HEIGHT * bd->rd->nSize;

#if GTK_CHECK_VERSION(4,0,0)
    child_allocation.x = (width - child_allocation.width) >> 1;
    child_allocation.y = (height - BOARD_HEIGHT * bd->rd->nSize) >> 1;
#else
    child_allocation.x = allocation->x + ((allocation->width - child_allocation.width) >> 1);
    child_allocation.y = allocation->y + ((allocation->height - BOARD_HEIGHT * bd->rd->nSize) >> 1);
#if GTK_CHECK_VERSION(3,0,0)
    /* right panel closed: centre the board in the whole window, as far as the player cards allow
     * (with the panel open it stays centred in the space next to the cards) */
    if (bd->rd->fShowGameInfo && fullW > 0 && pwPanelPane && !gtk_widget_get_visible(pwPanelPane)) {
        gint xc = fullX + ((fullW - child_allocation.width) >> 1);

        child_allocation.x = MAX(allocation->x, xc);
    }
#endif
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4, 0, 0)
    {
        gint min_width, min_height;
        gtk_widget_get_preferred_width(bd->drawing_area, &min_width, NULL);
        gtk_widget_get_preferred_height(bd->drawing_area, &min_height, NULL);
        g_assert(child_allocation.width >= min_width);
        g_assert(child_allocation.height >= min_height);
    }
#endif
#if GTK_CHECK_VERSION(4,0,0)
    gtk_widget_size_allocate(bd->drawing_area, &child_allocation, -1);
#else
    gtk_widget_size_allocate(bd->drawing_area, &child_allocation);
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4, 0, 0)
    /* Analyze / Game Review: centred above the board, in the middle of the free strip between the top of the area
     * and the board (board_size_allocate keeps 112 px free in the analysis layout) */
    if (bd->topbar && gtk_widget_get_visible(bd->topbar)) {
        GtkRequisition rq;
        GtkAllocation ta;
        gint freeAbove = child_allocation.y - allocation->y;

        gtk_widget_get_preferred_size(bd->topbar, &rq, NULL);
        ta.width = rq.width;
        ta.height = rq.height;
        ta.x = child_allocation.x + ((child_allocation.width - rq.width) >> 1);
        ta.y = allocation->y + MAX(0, (freeAbove - rq.height) >> 1);
        gtk_widget_size_allocate(bd->topbar, &ta);
    }
#endif

    /* allocation for dice area */

    if (bd->rd->fDiceArea
#if defined(USE_BOARD3D)
        && (display_is_2d(bd->rd))
#endif
        ) {
        child_allocation.width = (2 * DIE_WIDTH + 1) * bd->rd->nSize;
        child_allocation.x += (BOARD_WIDTH - (2 * DIE_WIDTH + 1)) * bd->rd->nSize;
        child_allocation.height = DIE_HEIGHT * bd->rd->nSize;
        child_allocation.y += BOARD_HEIGHT * bd->rd->nSize + 1;
#if GTK_CHECK_VERSION(4,0,0)
        gtk_widget_size_allocate(bd->dice_area, &child_allocation, -1);
#else
        gtk_widget_size_allocate(bd->dice_area, &child_allocation);
#endif
    }
}

static void
AddChild(GtkWidget * pw, GtkRequisition * pr)
{

    GtkRequisition r;

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_get_preferred_size(pw, &r, NULL);
#else
    gtk_widget_size_request(pw, &r);
#endif

    if (r.width > pr->width)
        pr->width = r.width;

    pr->height += r.height;
}

static void
board_size_request(GtkWidget * pw, GtkRequisition * pr)
{

    BoardData *bd;

    if (!pr)
        return;

    pr->width = pr->height = 0;

    if (!pw)
        return;

    bd = BOARD(pw)->board_data;

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    {
        /* the player cards are a column to the left of the board */
        GtkRequisition rt;
        int h = BOARD_HEIGHT + 2;

        gtk_widget_get_preferred_size(bd->table, &rt, NULL);
        if (bd->rd->fDiceArea)
            h += DIE_HEIGHT;
        pr->width = BOARD_WIDTH + rt.width;
        pr->height = MAX(h, rt.height);
        return;
    }
#endif

    AddChild(bd->table, pr);

    if (bd->rd->fDiceArea)
        pr->height += DIE_HEIGHT;

    if (pr->width < BOARD_WIDTH)
        pr->width = BOARD_WIDTH;

    pr->height += BOARD_HEIGHT + 2;
}

#if GTK_CHECK_VERSION(3,0,0)
static void
board_get_preferred_width(GtkWidget * widget, gint * minimal_width, gint * natural_width)
{
    GtkRequisition requisition;
    board_size_request(widget, &requisition);
    *minimal_width = *natural_width = requisition.width;
}

static void
board_get_preferred_height(GtkWidget * widget, gint * minimal_height, gint * natural_height)
{
    GtkRequisition requisition;
    board_size_request(widget, &requisition);
    *minimal_height = *natural_height = requisition.height;
}
#endif

static void
board_realize(GtkWidget * board)
{

    BoardData *bd = BOARD(board)->board_data;

    if (GTK_WIDGET_CLASS(parent_class)->realize)
        GTK_WIDGET_CLASS(parent_class)->realize(board);

    board_create_pixmaps(board, bd);
}

static void
board_show_child(GtkWidget * pwChild, BoardData * pbd)
{
    if (pwChild != pbd->dice_area)
        widget_set_visible_compat(pwChild);

}

/* Show all children except the dice area; that one hides and shows
 * itself. */
static void
board_show_all(GtkWidget * pw)
{

    BoardData *bd = BOARD(pw)->board_data;

#if GTK_CHECK_VERSION(4, 0, 0)
    if (bd->table)
        board_show_child(bd->table, bd);

    if (bd->drawing_area)
        board_show_child(bd->drawing_area, bd);

    /* Intentionally skip bd->dice_area. */
#else
    gtk_container_foreach(GTK_CONTAINER(pw), (GtkCallback) board_show_child, bd);
#endif

    gtk_widget_show(pw);
}

static void
UpdateCrawfordToggle(GtkWidget * UNUSED(pw), BoardData * bd)
{
    int anScoreNew[2];
    int allowCrawford;

    /* Adjust the crawford toggle box by disabling it when the score & matchlen
     * make crawford impossible */
    int nMatchLen = (int) gtk_adjustment_get_value(GTK_ADJUSTMENT(bd->amatch));
    anScoreNew[0] = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->score0)));
    anScoreNew[1] = (int) gtk_adjustment_get_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(bd->score1)));
    allowCrawford = ((nMatchLen > 0) && (anScoreNew[0] != anScoreNew[1]) &&
                     (((nMatchLen - anScoreNew[0]) == 1) ||
                      ((nMatchLen - anScoreNew[1]) == 1)) && (anScoreNew[0] < nMatchLen && anScoreNew[1] < nMatchLen));
    gtk_widget_set_sensitive(bd->crawford, allowCrawford);
    if (!allowCrawford && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(bd->crawford)) == TRUE)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->crawford), FALSE);
}

static void
match_change_val(GtkWidget *UNUSED(pw), BoardData *bd)
{
    int nMatchLen = (int) gtk_adjustment_get_value(GTK_ADJUSTMENT(bd->amatch));

    if (nMatchLen && gtk_widget_get_parent(GTK_WIDGET(bd->jacoby))) {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->jacoby), fJacoby);

#if GTK_CHECK_VERSION(4, 0, 0)
        gtk_box_remove(GTK_BOX(bd->pwvboxcnt), bd->jacoby);
        gtk_box_append(GTK_BOX(bd->pwvboxcnt), bd->crawford);
#else
        gtk_container_remove(GTK_CONTAINER(bd->pwvboxcnt), bd->jacoby);
        gtk_container_add(GTK_CONTAINER(bd->pwvboxcnt), bd->crawford);
#endif

        gtk_widget_show(bd->crawford);
    } else if (nMatchLen == 0 && gtk_widget_get_parent(GTK_WIDGET(bd->crawford))) {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->crawford), FALSE);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->jacoby), fJacoby);

#if GTK_CHECK_VERSION(4, 0, 0)
        gtk_box_remove(GTK_BOX(bd->pwvboxcnt), bd->crawford);
        gtk_box_append(GTK_BOX(bd->pwvboxcnt), bd->jacoby);
#else
        gtk_container_remove(GTK_CONTAINER(bd->pwvboxcnt), bd->crawford);
        gtk_container_add(GTK_CONTAINER(bd->pwvboxcnt), bd->jacoby);
#endif

        gtk_widget_show(bd->jacoby);
    }
}

static void
board_set_crawford(GtkWidget * UNUSED(pw), BoardData * bd)
{
    /* Don't allow changes unless editing */
    if (!ToolbarIsEditing(pwToolbar)) {
        SetCrawfordToggle(bd);
        outputl(_("You can only change whether this is the Crawford game when editing"));
        outputx();
    }
}

static void
board_set_jacoby(GtkWidget * UNUSED(pw), BoardData * bd)
{
    /* Don't allow changes unless editing */
    if (!ToolbarIsEditing(pwToolbar)) {
        SetJacobyToggle(bd);
        outputl(_("You can only enable Jacoby while editing a position"));
        outputx();
    }
}


static void
DrawAlphaImage(cairo_t * cr, int x, int y, unsigned char *puchSrc, int nStride, int cx, int cy)
{

    unsigned char *puch, *puchDest, *auch = g_alloca(cx * cy * 4);
    int ix, iy;
    GdkPixbuf *ppb;

    puchDest = auch;
    puch = puchSrc;
    nStride -= cx * 4;

    for (iy = 0; iy < cy; iy++) {
        for (ix = 0; ix < cx; ix++) {
            puchDest[0] = (unsigned char) (puch[0] * 0x100 / (0x100 - puch[3]));
            puchDest[1] = (unsigned char) (puch[1] * 0x100 / (0x100 - puch[3]));
            puchDest[2] = (unsigned char) (puch[2] * 0x100 / (0x100 - puch[3]));
            puchDest[3] = (unsigned char) (0xFF - puch[3]);

            puch += 4;
            puchDest += 4;
        }
        puch += nStride;
    }

    ppb = gdk_pixbuf_new_from_data(auch, GDK_COLORSPACE_RGB, TRUE, 8, cx, cy, cx * 4, NULL, NULL);
    gdk_cairo_set_source_pixbuf(cr, ppb, x, y);
    cairo_paint(cr);
    g_object_unref(G_OBJECT(ppb));
}

extern void
DrawDie(cairo_t * cr, unsigned char *achDice[], unsigned
        char *achPip[], const int s, int x, int y, int
        fColour, int n, int alpha)
{

    int ix, iy, afPip[9];
    GdkPixbuf *pixbuf;

    if (alpha)
        DrawAlphaImage(cr, x, y, achDice[fColour], DIE_WIDTH * s * 4, DIE_WIDTH * s, DIE_HEIGHT * s);
    else
        draw_rgb_image(cr, achDice[fColour], x, y, DIE_WIDTH * s, DIE_HEIGHT * s);

    afPip[0] = afPip[8] = (n == 2) || (n == 3) || (n == 4) || (n == 5) || (n == 6);
    afPip[1] = afPip[7] = 0;
    afPip[2] = afPip[6] = (n == 4) || (n == 5) || (n == 6);
    afPip[3] = afPip[5] = n == 6;
    afPip[4] = n & 1;

    pixbuf = gdk_pixbuf_new_from_data(achPip[fColour], GDK_COLORSPACE_RGB, FALSE, 8, s, s, s * 3, NULL, NULL);

    for (iy = 0; iy < 3; iy++)
        for (ix = 0; ix < 3; ix++)
            if (afPip[iy * 3 + ix]) {
                gdk_cairo_set_source_pixbuf(cr, pixbuf, (int) (s * 1.25 + x + 1.25 * s * ix),
                                            (int) (s * 1.25 + y + 1.25 * s * iy));
                cairo_paint(cr);
            }

    g_object_unref(pixbuf);
}

static gboolean
dice_draw(GtkWidget * UNUSED(dice), cairo_t * cr, BoardData * bd)
{

    if (bd->rd->nSize == 0 || bd->diceShown == DICE_NOT_SHOWN)
        return TRUE;

    DrawDie(cr, bd->ri.achDice, bd->ri.achPip, bd->rd->nSize, 0, 0, bd->turn > 0, bd->diceRoll[0], TRUE);
    DrawDie(cr, bd->ri.achDice, bd->ri.achPip,
            bd->rd->nSize, (DIE_WIDTH + 1) * bd->rd->nSize, 0, bd->turn > 0, bd->diceRoll[1], TRUE);

    return TRUE;
}

#if ! GTK_CHECK_VERSION(3,0,0)
static gboolean
dice_expose(GtkWidget * dice, GdkEventExpose * UNUSED(event), BoardData * bd)
{
    cairo_t *cr;

    cr = gdk_cairo_create(gtk_widget_get_window(dice));
    dice_draw(dice, cr, bd);
    cairo_destroy(cr);

    return TRUE;
}
#endif

static gboolean
dice_press(GtkWidget * UNUSED(dice), GdkEvent * UNUSED(event), BoardData * UNUSED(bd))
{
    quick_roll();

    return TRUE;
}

static gboolean
key_press(GtkWidget * UNUSED(pw), GdkEvent * UNUSED(event), void *p)
{
    if (ed.active)
        board_edit_set_roll(p != NULL);

    return TRUE;
}

/* Create a widget to display a single chequer (used as a key in the
 * player table). */
static GtkWidget *
chequer_key_new(int iPlayer, Board * board)
{
    GtkWidget *pw, *pwImage;
    BoardData *bd = board->board_data;
    char sz[128];

#if GTK_CHECK_VERSION(4, 0, 0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_event_box_new();

    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pw), FALSE);
    bd->appmKey[iPlayer] = gtk_locdef_surface_create(GTK_WIDGET(board), 20, 20);

    pwImage = gtk_locdef_image_new_from_surface(bd->appmKey[iPlayer]);

    gtk_container_add(GTK_CONTAINER(pw), pwImage);

    gtk_widget_add_events(pw, GDK_BUTTON_PRESS_MASK);

    g_signal_connect(G_OBJECT(pw), "button_press_event", G_CALLBACK(key_press), iPlayer ? pw : NULL);

    sprintf(sz, _("Set player %d on roll."), iPlayer);
    gtk_widget_set_tooltip_text(pw, sz);
#endif

    return pw;
}

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
/* New interface: the player cards are a column to the left of the board. The match card holds the
 * cube value and the Auto Roll switch (tied to the "automatic roll" setting). */
static GtkWidget *pwCubeValueLabel = NULL;
static GtkWidget *pwRematchButton = NULL;

static void
RematchClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKRematch();
}

extern void
GTKShowRematch(int f)
{
    if (pwRematchButton)
        gtk_widget_set_visible(pwRematchButton, f != 0);
}

extern void
GTKUpdateMatchCard(void)
{
    if (pwCubeValueLabel) {
        gchar *sz = g_strdup_printf("%d", ms.nCube);

        gtk_label_set_text(GTK_LABEL(pwCubeValueLabel), sz);
        g_free(sz);
    }
}
#else
extern void
GTKUpdateMatchCard(void)
{
}

extern void
GTKShowRematch(int UNUSED(f))
{
}
#endif

static void
init_game_info(Board *board, BoardData *bd)
{
    GtkWidget *pw;
    GtkWidget *pwFrame;
    GtkWidget *pwFrame1 = NULL;
    GtkWidget *pwvbox;

#if GTK_CHECK_VERSION(3,0,0)
#if GTK_CHECK_VERSION(4,0,0)
    bd->table = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    /* player cards: a vertical column (opponent, match, own) that board_size_allocate puts to the left */
    bd->table = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_size_request(bd->table, 210, -1);
    gtk_container_set_border_width(GTK_CONTAINER(bd->table), 8);
#endif
#else
    bd->table = gtk_hbox_new(FALSE, 0);
#endif

    /* Initialize board data */
    bd->key0 = chequer_key_new(0, board);
    bd->mname0 = gtk_multiview_new();
    bd->name0 = gtk_entry_new();
    bd->lname0 = gtk_label_new(NULL);
    bd->mscore0 = gtk_multiview_new();
    bd->ascore0 = GTK_ADJUSTMENT(gtk_adjustment_new(0, 0, 32767, 1, 1, 0));
    bd->score0 = gtk_spin_button_new(GTK_ADJUSTMENT(bd->ascore0), 1, 0);
    bd->lscore0 = gtk_label_new(NULL);
    bd->key1 = chequer_key_new(1, board);
    bd->mname1 = gtk_multiview_new();
    bd->name1 = gtk_entry_new();
    bd->lname1 = gtk_label_new(NULL);
    bd->mscore1 = gtk_multiview_new();
    bd->ascore1 = GTK_ADJUSTMENT(gtk_adjustment_new(0, 0, 32767, 1, 1, 0));
    bd->score1 = gtk_spin_button_new(GTK_ADJUSTMENT(bd->ascore1), 1, 0);
    bd->lscore1 = gtk_label_new(NULL);
    bd->pipcountlabel0 = gtk_label_new(NULL);
    bd->pipcount0 = gtk_label_new(NULL);
    bd->pipcountlabel1 = gtk_label_new(NULL);
    bd->pipcount1 = gtk_label_new(NULL);
    bd->amatch = GTK_ADJUSTMENT(gtk_adjustment_new(0, 0, MAXSCORE, 1, 1, 0));
    bd->match = gtk_spin_button_new(GTK_ADJUSTMENT(bd->amatch), 1, 0);
    bd->wmove = gtk_label_new(NULL);
    bd->mmatch = gtk_multiview_new();
    bd->lmatch = gtk_label_new(NULL);
    bd->crawford = gtk_check_button_new_with_label(_("Crawford game"));
    bd->jacoby = gtk_check_button_new_with_label(_("Jacoby"));
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* the box is read-only outside Edit mode (so it is "disabled"), but the label must light up in a Crawford game */
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->crawford), "gnubg-crawford");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->jacoby), "gnubg-crawford");
#endif
#if GTK_CHECK_VERSION(4, 0, 0)
    bd->pwvboxcnt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    bd->pwvboxcnt = gtk_event_box_new();
#endif

    /* Skip rendering when necessary */
    if (inPreviewWindow)
        return;

    /* Render game info section */

#if GTK_CHECK_VERSION(4,0,0)
    gtk_box_append(GTK_BOX(board), bd->table);
#else
    gtk_box_pack_end(GTK_BOX(board), bd->table, FALSE, TRUE, 0);
#endif

    /*
     * player 0
     */

    pwFrame = gtk_frame_new(NULL);
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    box_append_compat(GTK_BOX(bd->table), pwFrame, FALSE, FALSE, 0);
#else
    box_append_compat(GTK_BOX(bd->table), pwFrame, TRUE, TRUE, 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
#endif

#if GTK_CHECK_VERSION(4,0,0)
    gtk_frame_set_child(GTK_FRAME(pwFrame), pwvbox);
#else
    gtk_container_add(GTK_CONTAINER(pwFrame), pwvbox);
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* round picture of the player (portrait of a bot, the shark fin for the computer, the initial for a human) */
    bd->pic0 = gtk_image_new();
    gtk_widget_set_halign(bd->pic0, GTK_ALIGN_CENTER);
    bd->picSize = 176;
    box_append_compat(GTK_BOX(pwvbox), board_photo_box(bd, bd->pic0, 0), FALSE, FALSE, 0);
#endif

    /* first row: picture of chequer + name of player */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);

    /* picture of chequer */
    box_append_compat(GTK_BOX(pw), bd->key0, FALSE, FALSE, 4);

    /* name of player */

    box_append_compat(GTK_BOX(pw), bd->mname0, FALSE, FALSE, 8);
    gtk_entry_set_max_length(GTK_ENTRY(bd->name0), MAX_NAME_LEN);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(bd->lname0, GTK_ALIGN_START);
    gtk_widget_set_valign(bd->lname0, GTK_ALIGN_CENTER);
#else
    gtk_misc_set_alignment(GTK_MISC(bd->lname0), 0, 0.5);
#endif

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(bd->mname0), bd->lname0);
    gtk_container_add(GTK_CONTAINER(bd->mname0), bd->name0);
#endif

    /* second row: "Score" + score */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);

    /* score label */

    box_append_compat(GTK_BOX(pw), gtk_label_new(_("Score:")), FALSE, FALSE, 4);

    /* score */


    box_append_compat(GTK_BOX(pw), bd->mscore0, FALSE, FALSE, 8);

    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(bd->score0), TRUE);

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(bd->mscore0), bd->lscore0);
    gtk_container_add(GTK_CONTAINER(bd->mscore0), bd->score0);
#endif

    /* third row: pip count and epc */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    gtk_widget_set_no_show_all(pw, TRUE);       /* the pips are drawn on the bar of the board instead */
#endif

    /* pip count label */

    box_append_compat(GTK_BOX(pw), bd->pipcountlabel0, FALSE, FALSE, 4);

    /* pip count */

    /* FIXME: this box looks different than that of the score above,
              probably because it contains only labels while the other
              has a an adjustment.
    */
    box_append_compat(GTK_BOX(pw), bd->pipcount0, FALSE, FALSE, 8);


    /*
     * player 1
     */

    pwFrame = gtk_frame_new(NULL);
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    pwFrame1 = pwFrame;         /* packed below, after the match card: order is opponent, match, own */
#else
    box_append_compat(GTK_BOX(bd->table), pwFrame, TRUE, TRUE, 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
#endif

#if GTK_CHECK_VERSION(4, 0, 0)
    gtk_frame_set_child(GTK_FRAME(pwFrame), pwvbox);
#else
    gtk_container_add(GTK_CONTAINER(pwFrame), pwvbox);
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    bd->pic1 = gtk_image_new();
    gtk_widget_set_halign(bd->pic1, GTK_ALIGN_CENTER);
    box_append_compat(GTK_BOX(pwvbox), board_photo_box(bd, bd->pic1, 1), FALSE, FALSE, 0);
#endif

    /* first row: picture of chequer + name of player */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);

    /* picture of chequer */

    box_append_compat(GTK_BOX(pw), bd->key1, FALSE, FALSE, 4);

    /* name of player */

    box_append_compat(GTK_BOX(pw), bd->mname1, FALSE, FALSE, 8);

    gtk_entry_set_max_length(GTK_ENTRY(bd->name1), MAX_NAME_LEN);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(bd->lname1, GTK_ALIGN_START);
    gtk_widget_set_valign(bd->lname1, GTK_ALIGN_CENTER);
#else
    gtk_misc_set_alignment(GTK_MISC(bd->lname1), 0, 0.5);
#endif

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(bd->mname1), bd->lname1);
    gtk_container_add(GTK_CONTAINER(bd->mname1), bd->name1);
#endif

    /* second row: "Score" + score */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);

    /* score label */

    box_append_compat(GTK_BOX(pw), gtk_label_new(_("Score:")), FALSE, FALSE, 4);

    /* score */

    box_append_compat(GTK_BOX(pw), bd->mscore1, FALSE, FALSE, 8);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(bd->score1), TRUE);

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(bd->mscore1), bd->lscore1);
    gtk_container_add(GTK_CONTAINER(bd->mscore1), bd->score1);
#endif

    /* third row: pip count and epc */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    gtk_widget_set_no_show_all(pw, TRUE);       /* the pips are drawn on the bar of the board instead */
#endif

    /* pip count label */

    box_append_compat(GTK_BOX(pw), bd->pipcountlabel1, FALSE, FALSE, 4);

    /* pip count */

    box_append_compat(GTK_BOX(pw), bd->pipcount1, FALSE, FALSE, 8);


    /*
     * move string, match length, crawford flag, dice
     */

    pwFrame = gtk_frame_new(NULL);

#if GTK_CHECK_VERSION(4,0,0)
    gtk_box_append(GTK_BOX(bd->table), pwFrame);
#else
#if GTK_CHECK_VERSION(3,0,0)
    gtk_box_pack_start(GTK_BOX(bd->table), pwFrame, TRUE, FALSE, 0);    /* middle card: takes the free height */
    gtk_widget_set_valign(pwFrame, GTK_ALIGN_CENTER);
#else
    gtk_box_pack_end(GTK_BOX(bd->table), pwFrame, FALSE, FALSE, 0);
#endif
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
#endif

#if GTK_CHECK_VERSION(4,0,0)
    gtk_frame_set_child(GTK_FRAME(pwFrame), pwvbox);
#else
    gtk_container_add(GTK_CONTAINER(pwFrame), pwvbox);
#endif

    /* move string */

    box_append_compat(GTK_BOX(pwvbox), bd->wmove, FALSE, FALSE, 0);
    gtk_widget_set_name(bd->wmove, "gnubg-move-current");

    /* match length */

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwvbox), pw, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    {
        /* the match card is as high as a player card: a small caption, the match length very large, "points" */
        GtkWidget *pwMatchTitle = gtk_label_new(_("MATCH"));

        gtk_style_context_add_class(gtk_widget_get_style_context(pwMatchTitle), "gnubg-matchcap");
        gtk_style_context_add_class(gtk_widget_get_style_context(bd->lmatch), "gnubg-matchnum");
        gtk_widget_set_halign(pwMatchTitle, GTK_ALIGN_CENTER);
        gtk_widget_set_halign(bd->mmatch, GTK_ALIGN_CENTER);
        box_append_compat(GTK_BOX(pw), pwMatchTitle, FALSE, FALSE, 0);
        box_append_compat(GTK_BOX(pw), bd->mmatch, FALSE, FALSE, 0);
        pwMatchPoints = gtk_label_new(_("points"));
        gtk_style_context_add_class(gtk_widget_get_style_context(pwMatchPoints), "gnubg-matchcap-small");
        gtk_widget_set_halign(pwMatchPoints, GTK_ALIGN_CENTER);
        box_append_compat(GTK_BOX(pw), pwMatchPoints, FALSE, FALSE, 0);
        gtk_widget_set_halign(bd->pwvboxcnt, GTK_ALIGN_CENTER);
        gtk_widget_set_margin_top(bd->pwvboxcnt, 8);
        gtk_widget_set_valign(pwvbox, GTK_ALIGN_CENTER);
        gtk_widget_set_vexpand(pwvbox, TRUE);
        pwMatchFrame = pwFrame;
        gtk_widget_set_size_request(pwMatchFrame, -1, MATCH_CARD_HEIGHT(176));
        /* the (empty) move string label above the match length took room and pushed the content down */
        gtk_widget_set_no_show_all(bd->wmove, TRUE);
        gtk_widget_hide(bd->wmove);
    }
#else
    box_append_compat(GTK_BOX(pw), bd->mmatch, FALSE, FALSE, 0);
#endif

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(bd->mmatch), bd->lmatch);
#endif

    g_signal_connect(G_OBJECT(bd->match), "value-changed", G_CALLBACK(match_change_val), bd);

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(bd->mmatch), bd->match);
#endif

    /* crawford and jacoby flag */

    /*    g_signal_connect( G_OBJECT( bd->crawford ), "toggled",
     * G_CALLBACK( board_set_crawford ), bd );
     * g_signal_connect( G_OBJECT( bd->jacoby ), "toggled",
     * G_CALLBACK( board_set_jacoby ), bd );
     */

// TODO
#if !GTK_CHECK_VERSION(4,0,0)
    if (ms.nMatchTo)
        gtk_container_add(GTK_CONTAINER(bd->pwvboxcnt), bd->crawford);
    else
        gtk_container_add(GTK_CONTAINER(bd->pwvboxcnt), bd->jacoby);
#endif

    box_append_compat(GTK_BOX(pwvbox), bd->pwvboxcnt, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* Auto Roll switch */
    /* the "Cube: n" row was removed (the cube is on the board); the label object is kept only because
     * other code still updates it */
    pwCubeValueLabel = g_object_ref_sink(gtk_label_new("1"));

    /* (the Auto Roll switch moved to the quick settings of the left menu) */

    /* Rematch: only after a match that was started from the Play, Bots or Custom screen is over */
    pwRematchButton = gtk_button_new_with_label(_("Rematch"));
    gtk_style_context_add_class(gtk_widget_get_style_context(pwRematchButton), "suggested-action");
    gtk_widget_set_margin_start(pwRematchButton, 8);
    gtk_widget_set_margin_end(pwRematchButton, 8);
    gtk_widget_set_margin_top(pwRematchButton, 8);
    gtk_widget_set_margin_bottom(pwRematchButton, 8);
    gtk_widget_set_tooltip_text(pwRematchButton, _("Play the same match again: same players, length, cube and dice"));
    g_signal_connect(pwRematchButton, "clicked", G_CALLBACK(RematchClicked), NULL);
    gtk_widget_set_no_show_all(pwRematchButton, TRUE);
    box_append_compat(GTK_BOX(pwvbox), pwRematchButton, FALSE, FALSE, 0);

    /* the own card goes last */
    box_append_compat(GTK_BOX(bd->table), pwFrame1, FALSE, FALSE, 0);

    gtk_style_context_add_class(gtk_widget_get_style_context(bd->lscore0), "gnubg-score");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->lscore1), "gnubg-score");
    gtk_style_context_add_class(gtk_widget_get_style_context(pwCubeValueLabel), "gnubg-score");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->lname0), "gnubg-playername");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->lname1), "gnubg-playername");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->pipcountlabel0), "gnubg-pips");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->pipcountlabel1), "gnubg-pips");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->pipcount0), "gnubg-pips");
    gtk_style_context_add_class(gtk_widget_get_style_context(bd->pipcount1), "gnubg-pips");
#endif

    g_object_ref(bd->jacoby);
    g_object_ref(bd->crawford);
#if !GTK_CHECK_VERSION(3,18,0)
    gtk_adjustment_value_changed(GTK_ADJUSTMENT(bd->amatch));
#endif
}

static void
board_init(Board * board)
{
    BoardData *bd = g_malloc0(sizeof(*bd));
#if !GTK_CHECK_VERSION(4, 0, 0)
    int signals;
#endif

#if GTK_CHECK_VERSION(3,0,0)
    gtk_orientable_set_orientation(GTK_ORIENTABLE(board), GTK_ORIENTATION_VERTICAL);
#endif

    board->board_data = bd;
    bd->widget = GTK_WIDGET(board);

    bd->drag_point = -1;

    bd->crawford_game = FALSE;
    bd->jacoby_flag = FALSE;
    bd->playing = FALSE;
    bd->cube_use = TRUE;
    bd->all_moves = NULL;

    bd->x_dice[0] = bd->x_dice[1] = -10;
    bd->diceRoll[0] = bd->diceRoll[1] = 0;

    /* board drawing area */

    bd->drawing_area = gtk_drawing_area_new();
    /* gtk_widget_set_name(GTK_WIDGET(bd->drawing_area), "background"); */
    gtk_widget_set_size_request(bd->drawing_area, BOARD_WIDTH, BOARD_HEIGHT);

#if !GTK_CHECK_VERSION(4, 0, 0)
    signals = GDK_EXPOSURE_MASK | GDK_STRUCTURE_MASK;
    if (!inPreviewWindow)
        signals |= GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON_MOTION_MASK | GDK_POINTER_MOTION_MASK |
            GDK_LEAVE_NOTIFY_MASK;

    gtk_widget_add_events(GTK_WIDGET(bd->drawing_area), signals);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_hexpand(bd->drawing_area, TRUE);
    gtk_widget_set_vexpand(bd->drawing_area, TRUE);
#endif
    box_append_compat(GTK_BOX(board), bd->drawing_area, TRUE, TRUE, 0);

#if defined(USE_BOARD3D)
    /* 3d board drawing area */
    widget3dValid = widget3dValid ? CreateGLWidget(bd, !inPreviewWindow) : FALSE;
    if (widget3dValid) {
        box_append_compat(GTK_BOX(board), GetDrawingArea3d(bd->bd3d), TRUE, TRUE, 0);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_set_hexpand(GetDrawingArea3d(bd->bd3d), TRUE);
        gtk_widget_set_vexpand(GetDrawingArea3d(bd->bd3d), TRUE);
#endif
    } else
        bd->bd3d = NULL;
#endif

    /* various stuff below the board */
    init_game_info(board, bd);

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* Analyze and Game Review above the board; shown only in the analysis layout (see board_update_actions) */
    if (!inPreviewWindow) {
        GtkWidget *btn;

        bd->topbar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
        btn = gtk_button_new_with_label(_("Analyze"));
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-top-button");
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-top-main");
        gtk_widget_set_can_focus(btn, FALSE);
        gtk_widget_set_tooltip_text(btn, _("Analyze the whole match (the level is set in Settings > Analysis)"));
        g_signal_connect(btn, "clicked", G_CALLBACK(board_topbar_analyze_clicked), NULL);
        gtk_box_pack_start(GTK_BOX(bd->topbar), btn, FALSE, FALSE, 0);
        btn = gtk_button_new_with_label(_("Game Review"));
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-top-button");
        gtk_widget_set_can_focus(btn, FALSE);
        g_signal_connect(btn, "clicked", G_CALLBACK(board_topbar_review_clicked), NULL);
        gtk_box_pack_start(GTK_BOX(bd->topbar), btn, FALSE, FALSE, 0);
        gtk_widget_show_all(bd->topbar);
        gtk_widget_set_no_show_all(bd->topbar, TRUE);
        gtk_widget_hide(bd->topbar);
        box_append_compat(GTK_BOX(board), bd->topbar, FALSE, FALSE, 0);
    } else
        bd->topbar = NULL;
#endif

    /* dice drawing area */

    // TODO
#if !GTK_CHECK_VERSION(4,0,0)
    gtk_container_add(GTK_CONTAINER(board), bd->dice_area = gtk_drawing_area_new());
#endif

    /* gtk_widget_set_name( GTK_WIDGET(bd->dice_area), "dice_area"); */
    gtk_widget_set_size_request(bd->dice_area, 2 * DIE_WIDTH + 1, DIE_HEIGHT);

#if !GTK_CHECK_VERSION(4, 0, 0)
    gtk_widget_add_events(GTK_WIDGET(bd->dice_area), GDK_EXPOSURE_MASK | GDK_BUTTON_PRESS_MASK | GDK_STRUCTURE_MASK);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    g_signal_connect(G_OBJECT(bd->drawing_area), "draw", G_CALLBACK(board_draw), bd);
#else
    g_signal_connect(G_OBJECT(bd->drawing_area), "expose_event", G_CALLBACK(board_expose), bd);
#endif
    g_signal_connect(G_OBJECT(bd->drawing_area), "button_press_event", G_CALLBACK(board_button_press), bd);
    g_signal_connect(G_OBJECT(bd->drawing_area), "button_release_event", G_CALLBACK(board_button_release), bd);
    g_signal_connect(G_OBJECT(bd->drawing_area), "motion_notify_event", G_CALLBACK(board_motion_notify), bd);
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    g_signal_connect(G_OBJECT(bd->drawing_area), "leave-notify-event", G_CALLBACK(board_leave_notify), bd);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    g_signal_connect(G_OBJECT(bd->dice_area), "draw", G_CALLBACK(dice_draw), bd);
#else
    g_signal_connect(G_OBJECT(bd->dice_area), "expose_event", G_CALLBACK(dice_expose), bd);
#endif
    g_signal_connect(G_OBJECT(bd->dice_area), "button_press_event", G_CALLBACK(dice_press), bd);

    g_signal_connect(G_OBJECT(bd->amatch), "value-changed", G_CALLBACK(score_changed), bd);
    g_signal_connect(G_OBJECT(bd->ascore0), "value-changed", G_CALLBACK(score_changed), bd);
    g_signal_connect(G_OBJECT(bd->ascore1), "value-changed", G_CALLBACK(score_changed), bd);

    UpdateCrawfordToggle(NULL, bd);
}

#if GTK_CHECK_VERSION(4, 0, 0)
static void
board_measure(
    GtkWidget *widget, GtkOrientation orientation, int for_size,
    int *minimum, int *natural, int *minimum_baseline, int *natural_baseline)
{
    GtkRequisition requisition;

    board_size_request(widget, &requisition);

    if (orientation == GTK_ORIENTATION_HORIZONTAL) {
        *minimum = requisition.width;
        *natural = requisition.width;
    } else {
        *minimum = requisition.height;
        *natural = requisition.height;
    }

    if (minimum_baseline)
        *minimum_baseline = -1;
    if (natural_baseline)
        *natural_baseline = -1;
}
#endif

static void
board_class_init(BoardClass *c)
{
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(c);

    parent_class = g_type_class_peek_parent(c);
    g_assert(parent_class);

    widget_class->size_allocate = board_size_allocate;

#if GTK_CHECK_VERSION(4, 0, 0)
    widget_class->measure = board_measure;
#elif GTK_CHECK_VERSION(3, 0, 0)
    widget_class->get_preferred_width = board_get_preferred_width;
    widget_class->get_preferred_height = board_get_preferred_height;
    widget_class->show_all = board_show_all;
#else
    widget_class->size_request = board_size_request;
    widget_class->show_all = board_show_all;
#endif

    widget_class->realize = board_realize;
}


#define N_CUBES_IN_WIDGET 7
static gboolean
cube_widget_draw(GtkWidget * cube, cairo_t * cr, BoardData * bd)
{

    int n, nValue;
    unsigned char *puch;
    int setSize = bd->rd->nSize;
    int cubeStride = setSize * CUBE_WIDTH * 4;
    int cubeFaceStride = setSize * CUBE_LABEL_WIDTH * 3;

    n = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(cube), "user_data"));
    if ((nValue = n % N_CUBES_IN_WIDGET - 1) == -1)
        nValue = 5;             /* use 64 cube for 1 */

    puch = g_alloca(cubeFaceStride * CUBE_LABEL_HEIGHT * setSize);

    CopyAreaRotateClip(puch, cubeFaceStride, 0, 0,
                       CUBE_LABEL_WIDTH * setSize,
                       CUBE_LABEL_HEIGHT * setSize,
                       TTachCubeFaces,
                       cubeFaceStride,
                       0, CUBE_LABEL_HEIGHT * setSize * nValue,
                       CUBE_LABEL_WIDTH * setSize, CUBE_LABEL_HEIGHT * setSize, 2 - n / N_CUBES_IN_WIDGET);
    DrawAlphaImage(cr, 0, 0, TTachCube, cubeStride, CUBE_WIDTH * setSize, CUBE_HEIGHT * setSize);
    draw_rgb_image(cr, puch, setSize, setSize, CUBE_LABEL_WIDTH * setSize, CUBE_LABEL_HEIGHT * setSize);

    return TRUE;
}

#if ! GTK_CHECK_VERSION(3,0,0)
static gboolean
cube_widget_expose(GtkWidget * cube, GdkEventExpose * UNUSED(event), BoardData * bd)
{
    cairo_t *cr;

    cr = gdk_cairo_create(gtk_widget_get_window(cube));
    cube_widget_draw(cube, cr, bd);
    cairo_destroy(cr);

    return TRUE;
}
#endif

static gboolean
cube_widget_press(GtkWidget * cube, GdkEvent * UNUSED(event), BoardData * UNUSED(bd))
{

    GtkWidget *pwTable = gtk_widget_get_parent(cube);
    int n = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(cube), "user_data"));
    int *an = g_object_get_data(G_OBJECT(pwTable), "user_data");

    an[0] = n % N_CUBES_IN_WIDGET;      /* value */
    if (n < N_CUBES_IN_WIDGET)
        an[1] = 0;              /* top player */
    else if (n < N_CUBES_IN_WIDGET * 2)
        an[1] = -1;             /* centred */
    else
        an[1] = 1;              /* bottom player */

#if GTK_CHECK_VERSION(4,0,0)
    gtk_window_destroy(GTK_WINDOW(pwTable));
#else
    gtk_widget_destroy(pwTable);
#endif

    return TRUE;
}

extern void
DestroySetCube(GObject * UNUSED(po), GtkWidget * pw)
{
    free(TTachCubeFaces);
    free(TTachCube);
#if GTK_CHECK_VERSION(4,0,0)
    gtk_window_destroy(GTK_WINDOW(pw));
#else
    gtk_widget_destroy(pw);
#endif
}

extern GtkWidget *
board_cube_widget(Board * board)
{
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pw;
#else
    GtkWidget *pw;
#endif
    GtkWidget *pwCube;
    BoardData *bd = board->board_data;
    int x, y;
    int setSize = bd->rd->nSize;

    int cubeStride = setSize * CUBE_WIDTH * 4;
    int cubeFaceStride = setSize * CUBE_LABEL_WIDTH * 3;
    renderdata rd;

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(pw), TRUE);
    gtk_grid_set_row_homogeneous(GTK_GRID(pw), TRUE);
#else
    pw = gtk_table_new(3, N_CUBES_IN_WIDGET, TRUE);
#endif

    CopyAppearance(&rd);
    rd.nSize = setSize;
#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {
        for (x = 0; x < 4; x++)
            rd.arCubeColour[x] = bd->rd->CubeMat.ambientColour[x];
    }
#endif

    TTachCube = malloc(cubeStride * setSize * CUBE_HEIGHT);
    TTachCubeFaces = malloc(cubeFaceStride * setSize * CUBE_LABEL_HEIGHT * 13);

    RenderCube(&rd, TTachCube, cubeStride);
    RenderCubeFaces(&rd, TTachCubeFaces, cubeFaceStride, TTachCube, cubeStride);

    for (y = 0; y <= 2; y++) {
        for (x = 0; x <= N_CUBES_IN_WIDGET - 1; x++) {
            pwCube = gtk_drawing_area_new();
            g_object_set_data(G_OBJECT(pwCube), "user_data", GINT_TO_POINTER((y * N_CUBES_IN_WIDGET + x)));
            gtk_widget_set_size_request(pwCube, CUBE_WIDTH * setSize, CUBE_HEIGHT * setSize);
#if !GTK_CHECK_VERSION(4, 0, 0)
            gtk_widget_add_events(pwCube, GDK_EXPOSURE_MASK | GDK_BUTTON_PRESS_MASK | GDK_STRUCTURE_MASK);
#endif
#if GTK_CHECK_VERSION(3,0,0)
            g_signal_connect(G_OBJECT(pwCube), "draw", G_CALLBACK(cube_widget_draw), bd);
            gtk_grid_attach(GTK_GRID(pw), pwCube, x, y, 1, 1);
#else
            g_signal_connect(G_OBJECT(pwCube), "expose_event", G_CALLBACK(cube_widget_expose), bd);
            gtk_table_attach_defaults(GTK_TABLE(pw), pwCube, x, x + 1, y, y + 1);
#endif
            g_signal_connect(G_OBJECT(pwCube), "button_press_event", G_CALLBACK(cube_widget_press), bd);
        }
    }

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_set_row_spacing(GTK_GRID(pw), 4 * setSize);
    gtk_grid_set_column_spacing(GTK_GRID(pw), 4 * setSize);
#else
    gtk_table_set_row_spacings(GTK_TABLE(pw), 4 * setSize);
    gtk_table_set_col_spacings(GTK_TABLE(pw), 2 * setSize);
#endif

#if GTK_CHECK_VERSION(4,0,0)
    gtk_widget_set_margin_top(pw, setSize);
    gtk_widget_set_margin_bottom(pw, setSize);
    gtk_widget_set_margin_start(pw, setSize);
    gtk_widget_set_margin_end(pw, setSize);
#else
    gtk_container_set_border_width(GTK_CONTAINER(pw), setSize);
#endif

    return pw;
}


static gboolean
setdice_widget_draw(GtkWidget * dice, cairo_t * cr, SetDiceData * sdd)
{
    int setSize = sdd->bd->rd->nSize;
    int n = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(dice), "user_data"));

    if (sdd->mdt == MT_FIRSTMOVE && (n % 6 == n / 6)) {
        DrawDie(cr, sdd->TTachGrayDice, sdd->TTachGrayPip, setSize, 0, 0, 0, n % 6 + 1, FALSE);
        DrawDie(cr, sdd->TTachGrayDice, sdd->TTachGrayPip, setSize, DIE_WIDTH * setSize, 0, 0, n / 6 + 1, FALSE);
    } else {
        int col1, col2;
        if (sdd->mdt == MT_STANDARD)
            col1 = col2 = (sdd->bd->turn == 1) ? 1 : 0;
        else if (sdd->mdt == MT_EDIT && (n % 6 == n / 6)) {
            col1 = 1;
            col2 = 0;
        } else
            col1 = col2 = ((n % 6) <= n / 6);

        DrawDie(cr, sdd->TTachDice, sdd->TTachPip, setSize, 0, 0, col1, n % 6 + 1, FALSE);
        DrawDie(cr, sdd->TTachDice, sdd->TTachPip, setSize, DIE_WIDTH * setSize, 0, col2, n / 6 + 1, FALSE);
    }
    return TRUE;
}

#if ! GTK_CHECK_VERSION(3,0,0)
static gboolean
setdice_widget_expose(GtkWidget * dice, GdkEventExpose * UNUSED(event), SetDiceData * sdd)
{
    cairo_t *cr = gdk_cairo_create(gtk_widget_get_window(dice));
    setdice_widget_draw(dice, cr, sdd);
    cairo_destroy(cr);

    return TRUE;
}
#endif

static gboolean
dice_widget_press(GtkWidget * dice, GdkEvent * UNUSED(event), BoardData * UNUSED(bd))
{
    GtkWidget *pwTable = gtk_widget_get_parent(gtk_widget_get_parent(dice));
    int n = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(dice), "user_data"));
    int *an = g_object_get_data(G_OBJECT(pwTable), "user_data");

    an[0] = n % 6 + 1;
    an[1] = n / 6 + 1;

#if GTK_CHECK_VERSION(4,0,0)
    {
        GtkRoot *root = gtk_widget_get_root(dice);

        if (GTK_IS_WINDOW(root))
            gtk_window_destroy(GTK_WINDOW(root));
    }
#else
    gtk_widget_destroy(gtk_widget_get_toplevel(dice));
#endif

    return TRUE;
}

static void
DestroySetDice(GtkWidget * po, void *data)
{
    SetDiceData *sdd = (SetDiceData *) data;
    free(sdd->TTachDice[0]);
    free(sdd->TTachDice[1]);
    free(sdd->TTachPip[0]);
    free(sdd->TTachPip[1]);
    free(sdd->TTachGrayDice[0]);
    free(sdd->TTachGrayPip[0]);

#if GTK_CHECK_VERSION(4,0,0)
    {
        GtkRoot *root = gtk_widget_get_root(po);

        if (GTK_IS_WINDOW(root))
            gtk_window_destroy(GTK_WINDOW(root));
    }
#else
    gtk_widget_destroy(gtk_widget_get_toplevel(po));
#endif

    g_free(sdd);
}

#if defined(USE_BOARD3D)
extern void
Copy3dDiceColour(renderdata * prd)
{
    if (display_is_3d(prd)) {
        int i, j;
        for (j = 0; j < 4; j++) {
            for (i = 0; i < 2; i++) {
                prd->aarColour[i][j] = prd->ChequerMat[i].ambientColour[j];
                prd->aarDiceColour[i][j] = prd->DiceMat[i].ambientColour[j];
                prd->aarDiceDotColour[i][j] = prd->DiceDotMat[i].ambientColour[j];
            }
        }
    }
}
#endif

extern GtkWidget *
board_dice_widget(Board * board, manualDiceType mdt)
{
    GtkWidget *main_table;
    GtkWidget *pw;
    GtkWidget *pwDice;
    GtkWidget *label;
    char *str;
    BoardData *bd = board->board_data;
    int x, y;
    int setSize = bd->rd->nSize;
    int diceStride = setSize * DIE_WIDTH * 4;
    int pipStride = setSize * 3;
    renderdata rd;
    SetDiceData *sdd = (SetDiceData *) g_malloc(sizeof(SetDiceData));

#if GTK_CHECK_VERSION(3,0,0)
    main_table = gtk_grid_new();
    pw = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(pw), TRUE);
    gtk_grid_set_row_homogeneous(GTK_GRID(pw), TRUE);
#else
    main_table = gtk_table_new(2, 2, FALSE);
    pw = gtk_table_new(6, 6, TRUE);
#endif

    sdd->bd = bd;
    sdd->mdt = mdt;

    if (mdt == MT_FIRSTMOVE) {
        str = g_strdup_printf(_("%s wins opening roll"), ap[0].szName);
        label = gtk_label_new(str);
        g_free(str);
    } else {
        int player = 0;
        if (mdt == MT_STANDARD)
            player = (bd->turn == 1) ? 1 : 0;
        str = g_strdup_printf(_("%s to roll"), ap[player].szName);
        label = gtk_label_new(str);
        g_free(str);
    }
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(main_table), label, 1, 0, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(main_table), label, 1, 2, 0, 1);
#endif

    if (mdt != MT_STANDARD) {
        if (mdt == MT_FIRSTMOVE) {
            str = g_strdup_printf(_("%s wins opening roll"), ap[1].szName);
            label = gtk_label_new(str);
            g_free(str);
        } else {
            str = g_strdup_printf(_("%s to roll"), ap[1].szName);
            label = gtk_label_new(str);
            g_free(str);
        }
#if !GTK_CHECK_VERSION(4,0,0)
        gtk_label_set_angle(GTK_LABEL(label), 90);
#endif
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(main_table), label, 0, 1, 1, 1);
#else
        gtk_table_attach_defaults(GTK_TABLE(main_table), label, 0, 1, 1, 2);
#endif
    }

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(main_table), pw, 1, 1, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(main_table), pw, 1, 2, 1, 2);
#endif

    CopyAppearance(&rd);
    rd.nSize = setSize;
#if defined(USE_BOARD3D)
    Copy3dDiceColour(&rd);
#endif
    sdd->TTachDice[0] = malloc(diceStride * setSize * DIE_HEIGHT);
    sdd->TTachDice[1] = malloc(diceStride * setSize * DIE_HEIGHT);
    sdd->TTachPip[0] = malloc(pipStride * setSize);
    sdd->TTachPip[1] = malloc(pipStride * setSize);

    RenderDice(&rd, sdd->TTachDice[0], sdd->TTachDice[1], diceStride, FALSE);
    RenderPips(&rd, sdd->TTachPip[0], sdd->TTachPip[1], pipStride);

    if (mdt == MT_FIRSTMOVE) {  /* Gray dice for doubles on first move */
        sdd->TTachGrayDice[0] = malloc(diceStride * setSize * DIE_HEIGHT);
        sdd->TTachGrayPip[0] = malloc(pipStride * setSize);

        rd.aarDiceColour[0][0] = rd.aarDiceColour[0][1] = rd.aarDiceColour[0][2] = .75;
        rd.aarDiceColour[1][0] = rd.aarDiceColour[1][1] = rd.aarDiceColour[1][2] = .75;
        rd.aarDiceDotColour[0][0] = rd.aarDiceDotColour[0][1] = rd.aarDiceDotColour[0][2] = .25;
        rd.aarDiceDotColour[1][0] = rd.aarDiceDotColour[1][1] = rd.aarDiceDotColour[1][2] = .25;
        rd.afDieColour[0] = rd.afDieColour[1] = 0;

        RenderDice(&rd, sdd->TTachGrayDice[0], sdd->TTachGrayDice[0], diceStride, FALSE);
        RenderPips(&rd, sdd->TTachGrayPip[0], sdd->TTachGrayPip[0], pipStride);
    } else
        sdd->TTachGrayDice[0] = sdd->TTachGrayPip[0] = NULL;

    for (y = 0; y < 6; y++) {
        for (x = 0; x < 6; x++) {
            pwDice = gtk_drawing_area_new();
            g_object_set_data(G_OBJECT(pwDice), "user_data", GINT_TO_POINTER((y * 6 + x)));
            gtk_widget_set_size_request(pwDice, 2 * DIE_WIDTH * setSize, DIE_HEIGHT * setSize);
#if !GTK_CHECK_VERSION(4, 0, 0)
            gtk_widget_add_events(pwDice, GDK_EXPOSURE_MASK | GDK_BUTTON_PRESS_MASK | GDK_STRUCTURE_MASK);
#endif
#if GTK_CHECK_VERSION(3,0,0)
            g_signal_connect(G_OBJECT(pwDice), "draw", G_CALLBACK(setdice_widget_draw), sdd);
            gtk_grid_attach(GTK_GRID(pw), pwDice, x, y, 1, 1);
#else
            g_signal_connect(G_OBJECT(pwDice), "expose_event", G_CALLBACK(setdice_widget_expose), sdd);
            gtk_table_attach_defaults(GTK_TABLE(pw), pwDice, x, x + 1, y, y + 1);
#endif
            g_signal_connect(G_OBJECT(pwDice), "button_press_event", G_CALLBACK(dice_widget_press), bd);
        }
    }

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_set_row_spacing(GTK_GRID(pw), 2 * setSize);
    gtk_grid_set_column_spacing(GTK_GRID(pw), 1 * setSize);
#else
    gtk_table_set_row_spacings(GTK_TABLE(pw), 2 * setSize);
    gtk_table_set_col_spacings(GTK_TABLE(pw), 1 * setSize);
#endif

#if GTK_CHECK_VERSION(4,0,0)
    gtk_widget_set_margin_top(pw, setSize);
    gtk_widget_set_margin_bottom(pw, setSize);
    gtk_widget_set_margin_start(pw, setSize);
    gtk_widget_set_margin_end(pw, setSize);
#else
    gtk_container_set_border_width(GTK_CONTAINER(pw), setSize);
#endif

    g_signal_connect(G_OBJECT(main_table), "destroy", G_CALLBACK(DestroySetDice), sdd);

    return main_table;
}

#if defined(USE_BOARD3D)
extern void
InitBoardData(BoardData * bd)
{                               /* Initialize some BoardData settings on new game start */
    /* Only needed for 3d board */
    if (display_is_3d(bd->rd)) {
        /* Move cube back to center */
        bd->cube = 0;
        bd->cube_owner = 0;
        bd->doubled = 0;

        bd->resigned = 0;

        /* Set dice so 3d roll happens */
        bd->diceShown = DICE_BELOW_BOARD;
        bd->diceRoll[0] = bd->diceRoll[1] = 0;

        UpdateShadows(bd->bd3d);
        updateFlagOccPos(bd, bd->bd3d);
        RecalcViewingVolume(bd);
    }
}
#endif
