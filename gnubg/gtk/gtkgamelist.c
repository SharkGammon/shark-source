/*
 * Copyright (C) 2004-2019 Jon Kinsey <jonkinsey@gmail.com>
 * Copyright (C) 2004-2026 the AUTHORS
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

#include "config.h"
#include "gtklocdefs.h"

#include <gtk/gtk.h>
#include <glib.h>
#include <stdlib.h>
#include <string.h>

#include "backgammon.h"
#include "gtk/gtkboard.h"
#include "drawboard.h"
#include "positionid.h"
#include "gtk/gtkgame.h"
#include "gtktoolbar.h"
#include "util.h"

static GtkListStore *plsGameList;
static GtkWidget *pwGameList;
static GtkStyle *psGameList, *psCurrent, *psCubeErrors[3], *psChequerErrors[3], *psLucky[N_LUCKS];
static GtkStyle *psGoodMoves[2];        /* great (!), brilliant (!!) */



static int
gtk_compare_fonts(GtkStyle * psOne, GtkStyle * psTwo)
{
    return pango_font_description_equal(psOne->font_desc, psTwo->font_desc);
}

static void
gtk_set_font(GtkStyle * psStyle, GtkStyle * psValue)
{
    pango_font_description_free(psStyle->font_desc);
    psStyle->font_desc = pango_font_description_copy(psValue->font_desc);
}

enum ListStoreColumns {
    GL_COL_MOVE_NUMBER,
    GL_COL_MOVE_STRING_0,
    GL_COL_MOVE_STRING_1,
    GL_COL_MOVE_RECORD_0,
    GL_COL_MOVE_RECORD_1,
    GL_COL_STYLE_0,
    GL_COL_STYLE_1,
    GL_COL_COMBINED,
    GL_COL_NUM_COLUMNS
};

/* the list is rebuilt while frozen: make sure it is drawn again with the new styles */
extern void
GL_Redraw(void)
{
    if (pwGameList)
        gtk_widget_queue_draw(pwGameList);
}

extern void
GTKClearMoveRecord(void)
{
    ToolbarEditStop(TRUE);      /* a new game record: the position editor (if open) is left */
    gtk_list_store_clear(plsGameList);
}

static void
GameListSelectRow(GtkTreeView * tree_view, gpointer UNUSED(p))
{
#if defined(USE_BOARD3D)
    BoardData *bd = BOARD(pwBoard)->board_data;
#endif
    moverecord *apmr[2], *pmr, *pmrPrev = NULL;
    gboolean fCombined;
    GtkTreePath *path;
    GtkTreeViewColumn *column;
    GtkTreeIter iter;
    int *pPlayer;
    listOLD *pl;

    /* GTK3 may emit cursor-changed while the gamelist is being rebuilt */
    if (frozen)
        return;

    ToolbarEditStop(TRUE);      /* going to another move: the position editor (if open) is left */

    gtk_tree_view_get_cursor(tree_view, &path, &column);
    if (!path)
        return;

    /* This didn't seem to happen with GTK2 but has been noticed with GTK3 */
    if (!column) {
        gtk_tree_path_free(path);
        return;
    }

    pPlayer = g_object_get_data(G_OBJECT(column), "player");
    if (!pPlayer) {
        gtk_tree_path_free(path);
        return;
    }

    gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, path);
    gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                       GL_COL_MOVE_RECORD_1, &apmr[1], GL_COL_COMBINED, &fCombined, -1);
    pmr = apmr[fCombined ? 0 : *pPlayer];

    /* Get previous move record */
    if (!fCombined && *pPlayer == 1)
        pmrPrev = apmr[0];
    else {
        if (!gtk_tree_path_prev(path))
            pmrPrev = NULL;
        else {
            gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, path);
            gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                               GL_COL_MOVE_RECORD_1, &apmr[1], GL_COL_COMBINED, &fCombined, -1);
            pmrPrev = apmr[fCombined ? 0 : 1];
        }
    }

    gtk_tree_path_free(path);

    if (!pmr && !pmrPrev)
        return;

    for (pl = plGame->plPrev; pl != plGame; pl = pl->plPrev) {
        g_assert(pl->p);
        if (pl == plGame->plPrev && pl->p == pmr && pmr && pmr->mt == MOVE_SETDICE)
            break;

        if (pl->p == pmrPrev && pmr != pmrPrev) {
            /* pmr = pmrPrev; */
            break;
        } else if (pl->plNext->p == pmr) {
            /* pmr = pl->p; */
            break;
        }
    }

    if (pl == plGame)
        /* couldn't find the moverecord they selected */
        return;

    plLastMove = pl;

    CalculateBoard();

    if (pmr && (pmr->mt == MOVE_NORMAL || pmr->mt == MOVE_SETDICE)) {
        /* roll dice */
        ms.gs = GAME_PLAYING;
        /* the player of the selected move is on roll: before the opening roll of a game nobody was, and then
         * the board would show no turn, so the move arrows could not be matched to it */
        ms.fMove = ms.fTurn = pmr->fPlayer;
        ms.anDice[0] = pmr->anDice[0];
        ms.anDice[1] = pmr->anDice[1];
    }
#if defined(USE_BOARD3D)
    if (display_is_3d(bd->rd)) {        /* Make sure dice are shown (and not rolled) */
        bd->diceShown = DICE_ON_BOARD;
        bd->diceRoll[0] = !ms.anDice[0];
    }
#endif

    UpdateSetting(&ms.nCube);
    UpdateSetting(&ms.fCubeOwner);
    UpdateSetting(&ms.fTurn);
    UpdateSetting(&ms.gs);

    SetMoveRecord(pl->p);

    ShowBoard();
}

extern void
GL_SetNames(void)
{
    gtk_tree_view_column_set_title(gtk_tree_view_get_column(GTK_TREE_VIEW(pwGameList), 1), underscore_escape(ap[0].szName));
    gtk_tree_view_column_set_title(gtk_tree_view_get_column(GTK_TREE_VIEW(pwGameList), 2), underscore_escape(ap[1].szName));
}

static void
SetColourIfDifferent(GdkColor cOrg[5], GdkColor cNew[5], GdkColor cDefault[5])
{
    int i;
    for (i = 0; i < 5; i++) {
        if (!gdk_color_equal(&cNew[i], &cDefault[i]))
            memcpy(&cOrg[i], &cNew[i], sizeof(GdkColor));
    }
}

#if GTK_CHECK_VERSION(3,0,0)
/* With GTK 3 a GtkStyle is only a compatibility object: GTK resets its colours whenever the
 * style of the widget is updated (this happens right after the game list has been rebuilt),
 * so the rows would lose their colours until they are styled again. The colours and the font
 * are therefore also kept as plain data on the style object, and that data is what is drawn. */
typedef struct {
    GdkRGBA bg, fg;
} glcolours;

static void
gdk_color_to_rgba(const GdkColor * color, GdkRGBA * rgba)
{
    rgba->red = color->red / 65535.0;
    rgba->green = color->green / 65535.0;
    rgba->blue = color->blue / 65535.0;
    rgba->alpha = 1.0;
}

static void
GetColours(GtkStyle * ps, glcolours * pc)
{
    const glcolours *pcStored = g_object_get_data(G_OBJECT(ps), "gl-colours");

    if (pcStored)
        *pc = *pcStored;
    else {
        gdk_color_to_rgba(&ps->base[GTK_STATE_NORMAL], &pc->bg);
        gdk_color_to_rgba(&ps->fg[GTK_STATE_NORMAL], &pc->fg);
    }
}

static const PangoFontDescription *
GetFont(GtkStyle * ps)
{
    const PangoFontDescription *pfd = g_object_get_data(G_OBJECT(ps), "gl-font");

    return pfd ? pfd : ps->font_desc;
}

static void
StoreColours(GtkStyle * ps, const glcolours * pc, const PangoFontDescription * pfd)
{
    glcolours *pcCopy = g_new(glcolours, 1);

    *pcCopy = *pc;
    g_object_set_data_full(G_OBJECT(ps), "gl-colours", pcCopy, g_free);
    if (pfd)
        g_object_set_data_full(G_OBJECT(ps), "gl-font", pango_font_description_copy(pfd),
                               (GDestroyNotify) pango_font_description_free);
}

/* remember what the style looks like right now */
static void
StoreStyle(GtkStyle * ps)
{
    glcolours c;

    gdk_color_to_rgba(&ps->base[GTK_STATE_NORMAL], &c.bg);
    gdk_color_to_rgba(&ps->fg[GTK_STATE_NORMAL], &c.fg);
    StoreColours(ps, &c, ps->font_desc);
}

static int
RGBAEqual(const GdkRGBA * a, const GdkRGBA * b)
{
    return a->red == b->red && a->green == b->green && a->blue == b->blue;
}

/* psCopy is a copy of psOld with the attributes of psNew that differ from psDefault applied */
static void
StoreCombinedStyle(GtkStyle * psCopy, GtkStyle * psOld, GtkStyle * psNew, GtkStyle * psDefault)
{
    glcolours o, n, d;
    const PangoFontDescription *pfd = GetFont(psOld);

    GetColours(psOld, &o);
    GetColours(psNew, &n);
    GetColours(psDefault, &d);

    if (!RGBAEqual(&n.bg, &d.bg))
        o.bg = n.bg;
    if (!RGBAEqual(&n.fg, &d.fg))
        o.fg = n.fg;
    if (GetFont(psNew) && GetFont(psDefault) && !pango_font_description_equal(GetFont(psNew), GetFont(psDefault)))
        pfd = GetFont(psNew);

    StoreColours(psCopy, &o, pfd);
}
#else
#define GetFont(ps) ((ps)->font_desc)
#endif

static void
UpdateStyle(GtkStyle * psStyle, GtkStyle * psNew, GtkStyle * psDefault)
{
    /* Only set changed attributes */
    SetColourIfDifferent(psStyle->fg, psNew->fg, psDefault->fg);
    SetColourIfDifferent(psStyle->bg, psNew->bg, psDefault->bg);
    SetColourIfDifferent(psStyle->base, psNew->base, psDefault->base);

    if (!gtk_compare_fonts(psNew, psDefault))
        gtk_set_font(psStyle, psNew);
}

void
GetStyleFromRCFile(GtkStyle ** ppStyle, const char *name, GtkStyle * psBase)
{                               /* Note gtk 1.3 doesn't seem to have a nice way to do this... */
    BoardData *bd = BOARD(pwBoard)->board_data;
    GtkStyle *psDefault, *psNew;
    GtkWidget *dummy, *temp;
    char styleName[100];
    /* Get default style so only changes to this are applied */
    temp = gtk_button_new();
    gtk_widget_ensure_style(temp);
    psDefault = gtk_widget_get_style(temp);

    /* Get Style from rc file */
    strcpy(styleName, "gnubg-");
    strcat(styleName, name);
    dummy = gtk_label_new("");
    gtk_widget_ensure_style(dummy);
    gtk_widget_set_name(dummy, styleName);
    /* Pack in box to make sure style is loaded */
    gtk_box_pack_start(GTK_BOX(bd->table), dummy, FALSE, FALSE, 0);
    psNew = gtk_widget_get_style(dummy);

    /* Base new style on base style passed in */
    *ppStyle = gtk_style_copy(psBase);
    /* Make changes to fg+bg and copy to selected states */
    if (!gdk_color_equal(&psNew->fg[GTK_STATE_ACTIVE], &psDefault->fg[GTK_STATE_ACTIVE]))
        memcpy(&(*ppStyle)->fg[GTK_STATE_NORMAL], &psNew->fg[GTK_STATE_ACTIVE], sizeof(GdkColor));
    if (!gdk_color_equal(&psNew->fg[GTK_STATE_NORMAL], &psDefault->fg[GTK_STATE_NORMAL]))
        memcpy(&(*ppStyle)->fg[GTK_STATE_NORMAL], &psNew->fg[GTK_STATE_NORMAL], sizeof(GdkColor));
    memcpy(&(*ppStyle)->fg[GTK_STATE_SELECTED], &(*ppStyle)->fg[GTK_STATE_NORMAL], sizeof(GdkColor));

    if (!gdk_color_equal(&psNew->base[GTK_STATE_NORMAL], &psDefault->base[GTK_STATE_NORMAL]))
        memcpy(&(*ppStyle)->base[GTK_STATE_NORMAL], &psNew->base[GTK_STATE_NORMAL], sizeof(GdkColor));
    memcpy(&(*ppStyle)->bg[GTK_STATE_SELECTED], &(*ppStyle)->base[GTK_STATE_NORMAL], sizeof(GdkColor));
    /* Update the font if different */
    if (!gtk_compare_fonts(psNew, psDefault))
        gtk_set_font(*ppStyle, psNew);

#if GTK_CHECK_VERSION(3,0,0)
    StoreStyle(*ppStyle);
#endif

    /* Remove useless widgets */
    gtk_widget_destroy(dummy);
    g_object_ref_sink(G_OBJECT(temp));
    g_object_unref(G_OBJECT(temp));
}



static void
RenderMoveString(GtkTreeViewColumn * tree_column, GtkCellRenderer * cell, GtkTreeModel * tree_model,
                 GtkTreeIter * iter, gpointer UNUSED(p))
{
    gchar *moveString;
    GtkStyle *style;
    int *pPlayer = g_object_get_data(G_OBJECT(tree_column), "player");

    gtk_tree_model_get(tree_model, iter, GL_COL_MOVE_STRING_0 + *pPlayer, &moveString,
                       GL_COL_STYLE_0 + *pPlayer, &style, -1);
    if (!style) {
        style = psGameList;
        g_object_ref(style);
    }

#if GTK_CHECK_VERSION(3,0,0)
    GdkRGBA bg;
    GdkRGBA fg;

    {
        glcolours c;

        GetColours(style, &c);
        bg = c.bg;
        fg = c.fg;
    }
#endif

#if GTK_CHECK_VERSION(3,0,0)
    /* Simple list (right panel redesign): no coloured cells. Only the current move is highlighted;
     * the quality of a move is shown by the mark (a dot) at the right end of the cell. */
    if (style == psCurrent)
        g_object_set(cell, "text", moveString, "cell-background-rgba", &bg, "foreground-rgba", &fg,
                     "font-desc", GetFont(style), NULL);
    else
        g_object_set(cell, "text", moveString, "cell-background-set", FALSE, "foreground-set", FALSE,
                     "font-desc", GetFont(style), NULL);
#else
    g_object_set(
        cell, "text", moveString,
        "background-gdk", &style->base[GTK_STATE_NORMAL],
        "foreground-gdk", &style->fg[GTK_STATE_NORMAL],
        "font-desc", GetFont(style), NULL);
#endif

    if (moveString)
        g_free(moveString);
    g_object_unref(style);
}

#if GTK_CHECK_VERSION(3,0,0)
/* ---- marks: a 12 px dot at the right end of each move (colours from docs\ui_design.txt) ---- */
enum {
    MARK_NORMAL, MARK_BEST, MARK_GREAT, MARK_BRILLIANT, MARK_MINOR, MARK_MISTAKE, MARK_BLUNDER, NUM_MARKS
};

static GdkPixbuf *apbMark[NUM_MARKS];
static GtkTreePath *pathCurrentRow;     /* the row of the current move (see GTKSetMoveRecord) */

/* The marks are shown only for analysed matches: not while a new match is being played (the program
 * analyses each move as it is played), but after "analyse match" or when a match file is loaded. */
static gboolean fShowMarks = FALSE;

/* tell the tree view that every row changed, so the cells are asked for their marks again */
static gboolean
RefreshAllRows(gpointer UNUSED(p))
{
    GtkTreeIter iter;
    gboolean ok = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(plsGameList), &iter);

    while (ok) {
        GtkTreePath *path = gtk_tree_model_get_path(GTK_TREE_MODEL(plsGameList), &iter);

        gtk_tree_model_row_changed(GTK_TREE_MODEL(plsGameList), path, &iter);
        gtk_tree_path_free(path);
        ok = gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &iter);
    }
    if (pwGameList)
        gtk_widget_queue_draw(pwGameList);
    return FALSE;
}

extern void
GL_ShowMarks(int f)
{
    fShowMarks = (f != 0);
    RefreshAllRows(NULL);
    /* the list is often rebuilt right after this call (end of an analysis): refresh once more when
     * the main loop is idle, i.e. after the new rows exist */
    g_idle_add(RefreshAllRows, NULL);
}

/* the round rating mark (see GTKRatingMarkDraw): same look and colours as everywhere else in the programme */
static GdkPixbuf *
MakeMarkPixbuf(int mark)
{
    const int h = 16, w = 16;
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t *cr = cairo_create(surf);
    GdkPixbuf *pb;

    GTKRatingMarkDraw(cr, w / 2.0, h / 2.0, 7.8, mark);
    cairo_destroy(cr);
    cairo_surface_flush(surf);
    pb = gdk_pixbuf_get_from_surface(surf, 0, 0, w, h);
    cairo_surface_destroy(surf);
    return pb;
}

static GdkPixbuf *
MarkPixbuf(int mark)
{
    if (!apbMark[mark])
        apbMark[mark] = MakeMarkPixbuf(mark);
    return apbMark[mark];
}
/* which mark a move gets; -1 = none (not analysed, or not a move that is judged) */
static int
MoveMark(const moverecord * pmr)
{
    skilltype st;
    gboolean fChequer, fCube;

    if (!pmr)
        return -1;
    switch (pmr->mt) {
    case MOVE_NORMAL:
        st = MIN(pmr->n.stMove, pmr->stCube);
        break;
    case MOVE_DOUBLE:
    case MOVE_TAKE:
    case MOVE_DROP:
        st = pmr->stCube;
        break;
    default:
        return -1;
    }

    if (st == SKILL_VERYBAD)
        return MARK_BLUNDER;
    if (st == SKILL_BAD)
        return MARK_MISTAKE;
    if (st == SKILL_DOUBTFUL)
        return MARK_MINOR;

    /* the move list is also filled while playing: only an analysed move has an evaluation setup */
    fChequer = (pmr->mt == MOVE_NORMAL && pmr->ml.cMoves > 0 && pmr->esChequer.et != EVAL_NONE);
    fCube = (pmr->CubeDecPtr && pmr->CubeDecPtr->esDouble.et != EVAL_NONE);

    if (fChequer) {
        /* a move that is not worse than the best one (difference 0.000 as shown) counts as best */
        if (pmr->n.iMove != 0 && pmr->n.iMove < pmr->ml.cMoves &&
            fabsf(pmr->ml.amMoves[0].rScore - pmr->ml.amMoves[pmr->n.iMove].rScore) >= 0.0005f)
            return -1;  /* analysed, not the best move, but no error either: no mark */
        if (pmr->n.nGood == 1)
            return MARK_GREAT;
        if (pmr->n.nGood == 2)
            return MARK_BRILLIANT;
        return -1;      /* best move: no dot in the list any more (the analysis card still says "Best move") */
    }
    if (fCube)
        return -1;      /* best cube action: no dot either */
    return -1;
}

/* The quality of the chequer play of a move (for the label in the analysis card): returns the same
 * mark numbers as the list uses (1 best, 2 great, 3 brilliant, 4 minor mistake, 5 mistake,
 * 6 blunder), or -1 for nothing. A move that is as good as the best one counts as best. */
extern int
GL_ChequerMark(void *p)
{
    const moverecord *pmr = p;

    if (!pmr || pmr->mt != MOVE_NORMAL)
        return -1;
    if (pmr->n.stMove == SKILL_VERYBAD)
        return MARK_BLUNDER;
    if (pmr->n.stMove == SKILL_BAD)
        return MARK_MISTAKE;
    if (pmr->n.stMove == SKILL_DOUBTFUL)
        return MARK_MINOR;
    if (pmr->ml.cMoves == 0 || pmr->esChequer.et == EVAL_NONE)
        return -1;
    if (pmr->n.iMove != 0 && pmr->n.iMove < pmr->ml.cMoves &&
        fabsf(pmr->ml.amMoves[0].rScore - pmr->ml.amMoves[pmr->n.iMove].rScore) >= 0.0005f)
        return -1;
    if (pmr->n.nGood == 1)
        return MARK_GREAT;
    if (pmr->n.nGood == 2)
        return MARK_BRILLIANT;
    return MARK_BEST;
}

static void
RenderMark(GtkTreeViewColumn * tree_column, GtkCellRenderer * cell, GtkTreeModel * tree_model,
           GtkTreeIter * iter, gpointer UNUSED(p))
{
    moverecord *pmr;
    GtkStyle *style;
    int *pPlayer = g_object_get_data(G_OBJECT(tree_column), "player");
    int mark;

    gtk_tree_model_get(tree_model, iter, GL_COL_MOVE_RECORD_0 + *pPlayer, &pmr,
                       GL_COL_STYLE_0 + *pPlayer, &style, -1);
    mark = fShowMarks ? MoveMark(pmr) : -1;
    g_object_set(cell, "pixbuf", mark >= 0 ? MarkPixbuf(mark) : NULL, NULL);

    if (style == psCurrent) {
        glcolours c;

        GetColours(style, &c);
        g_object_set(cell, "cell-background-rgba", &c.bg, NULL);
    } else
        g_object_set(cell, "cell-background-set", FALSE, NULL);
    if (style)
        g_object_unref(style);
}

/* empty cell at the end: only carries the highlight of the current move */
static void
RenderFiller(GtkTreeViewColumn * tree_column, GtkCellRenderer * cell, GtkTreeModel * tree_model,
             GtkTreeIter * iter, gpointer UNUSED(p))
{
    GtkStyle *style;
    int *pPlayer = g_object_get_data(G_OBJECT(tree_column), "player");

    gtk_tree_model_get(tree_model, iter, GL_COL_STYLE_0 + *pPlayer, &style, -1);
    if (style == psCurrent) {
        glcolours c;

        GetColours(style, &c);
        g_object_set(cell, "cell-background-rgba", &c.bg, NULL);
    } else
        g_object_set(cell, "cell-background-set", FALSE, NULL);
    if (style)
        g_object_unref(style);
}
#endif

static void
CreateStyles(GtkWidget * UNUSED(widget), gpointer UNUSED(p))
{
    GtkStyle *ps;

    gtk_widget_ensure_style(pwGameList);
    GetStyleFromRCFile(&ps, "gnubg", gtk_widget_get_style(pwGameList));
    ps->base[GTK_STATE_SELECTED] =
        ps->base[GTK_STATE_ACTIVE] =
        ps->base[GTK_STATE_NORMAL] = gtk_widget_get_style(pwGameList)->base[GTK_STATE_NORMAL];
    ps->fg[GTK_STATE_SELECTED] =
        ps->fg[GTK_STATE_ACTIVE] = ps->fg[GTK_STATE_NORMAL] = gtk_widget_get_style(pwGameList)->fg[GTK_STATE_NORMAL];
    gtk_widget_set_style(pwGameList, ps);

    psGameList = gtk_style_copy(ps);
    psGameList->bg[GTK_STATE_SELECTED] = psGameList->bg[GTK_STATE_NORMAL] = ps->base[GTK_STATE_NORMAL];

    psCurrent = gtk_style_copy(psGameList);
    psCurrent->bg[GTK_STATE_SELECTED] = psCurrent->bg[GTK_STATE_NORMAL] =
        psCurrent->base[GTK_STATE_SELECTED] = psCurrent->base[GTK_STATE_NORMAL] = psGameList->fg[GTK_STATE_NORMAL];
    psCurrent->fg[GTK_STATE_SELECTED] = psCurrent->fg[GTK_STATE_NORMAL] = psGameList->bg[GTK_STATE_NORMAL];
#if GTK_CHECK_VERSION(3,0,0)
    StoreStyle(psGameList);
    StoreStyle(psCurrent);
#endif

    GetStyleFromRCFile(&psCubeErrors[SKILL_VERYBAD], "gamelist-cube-blunder", psGameList);
    GetStyleFromRCFile(&psCubeErrors[SKILL_BAD], "gamelist-cube-error", psGameList);
    GetStyleFromRCFile(&psCubeErrors[SKILL_DOUBTFUL], "gamelist-cube-doubtful", psGameList);

    GetStyleFromRCFile(&psChequerErrors[SKILL_VERYBAD], "gamelist-chequer-blunder", psGameList);
    GetStyleFromRCFile(&psChequerErrors[SKILL_BAD], "gamelist-chequer-error", psGameList);
    GetStyleFromRCFile(&psChequerErrors[SKILL_DOUBTFUL], "gamelist-chequer-doubtful", psGameList);

    GetStyleFromRCFile(&psLucky[LUCK_VERYBAD], "gamelist-luck-bad", psGameList);
    GetStyleFromRCFile(&psLucky[LUCK_VERYGOOD], "gamelist-luck-good", psGameList);

    GetStyleFromRCFile(&psGoodMoves[0], "gamelist-chequer-great", psGameList);
    GetStyleFromRCFile(&psGoodMoves[1], "gamelist-chequer-brilliant", psGameList);

}

/* Left/right arrow keys step through the moves of both players in order: right goes from the
 * first player's cell to the second player's cell of the same row, and from there to the first
 * player's cell of the next row; left does the reverse. Empty cells are skipped.
 * The whole move is done here (not by the tree view's own column handling), because the tree view
 * emits "cursor-changed" before it updates the focused column. */

/* what a row of the game list contains */
static gboolean
GameListRowInfo(GtkTreePath * path, gboolean * pfCombined, gboolean * pfHas0, gboolean * pfHas1)
{
    GtkTreeIter iter;
    moverecord *apmr[2];

    if (!gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, path))
        return FALSE;
    gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                       GL_COL_MOVE_RECORD_1, &apmr[1], GL_COL_COMBINED, pfCombined, -1);
    *pfHas0 = (apmr[0] != NULL);
    *pfHas1 = (apmr[1] != NULL);
    return TRUE;
}

static gboolean
GameListKeyPress(GtkWidget * widget, GdkEventKey * event, gpointer UNUSED(p))
{
#if GTK_CHECK_VERSION(3,0,0)
    const guint keyRight = GDK_KEY_Right, keyLeft = GDK_KEY_Left;
#else
    const guint keyRight = GDK_Right, keyLeft = GDK_Left;
#endif
    GtkTreeView *tree_view = GTK_TREE_VIEW(widget);
    GtkTreePath *path;
    GtkTreeViewColumn *column;
    gboolean fCombined, fHas0, fHas1, fRight = (event->keyval == keyRight);
    int *pPlayer, side, newSide;

    if ((event->keyval != keyRight && event->keyval != keyLeft) ||
        (event->state & gtk_accelerator_get_default_mod_mask()) || frozen)
        return FALSE;

    gtk_tree_view_get_cursor(tree_view, &path, &column);
    if (!path || !column) {
        if (path)
            gtk_tree_path_free(path);
        return FALSE;
    }
    pPlayer = g_object_get_data(G_OBJECT(column), "player");
    if (!pPlayer || !GameListRowInfo(path, &fCombined, &fHas0, &fHas1)) {
        gtk_tree_path_free(path);
        return FALSE;
    }
    side = fCombined ? 0 : *pPlayer;
    newSide = side;

    if (fRight) {
        if (side == 0 && !fCombined && fHas1)
            newSide = 1;
        else {
            gtk_tree_path_next(path);
            if (!GameListRowInfo(path, &fCombined, &fHas0, &fHas1)) {
                gtk_tree_path_free(path);   /* last row: stay */
                return TRUE;
            }
            newSide = (fCombined || fHas0) ? 0 : 1;
        }
    } else {
        if (side == 1 && fHas0)
            newSide = 0;
        else {
            if (!gtk_tree_path_prev(path) || !GameListRowInfo(path, &fCombined, &fHas0, &fHas1)) {
                gtk_tree_path_free(path);   /* first row: stay */
                return TRUE;
            }
            newSide = (fCombined || !fHas1) ? 0 : 1;
        }
    }

    /* set_cursor emits "cursor-changed" while the old column is still focused: block it and call
     * the handler ourselves once the new column is set */
    g_signal_handlers_block_by_func(tree_view, G_CALLBACK(GameListSelectRow), NULL);
    gtk_tree_view_set_cursor(tree_view, path, gtk_tree_view_get_column(tree_view, 1 + newSide), FALSE);
    g_signal_handlers_unblock_by_func(tree_view, G_CALLBACK(GameListSelectRow), NULL);
    gtk_tree_path_free(path);
    GameListSelectRow(tree_view, NULL);
    return TRUE;
}

extern GtkWidget *
GL_Create(void)
{
    static int player[] = { 0, 1 };
    GtkTreeViewColumn *column;
    GtkCellRenderer *renderer;
    gint nMaxWidth;
    PangoRectangle logical_rect;
    PangoLayout *layout;
    int i;

    plsGameList = gtk_list_store_new(GL_COL_NUM_COLUMNS, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING,
                                     G_TYPE_POINTER, G_TYPE_POINTER, G_TYPE_OBJECT, G_TYPE_OBJECT, G_TYPE_BOOLEAN);

    pwGameList = gtk_tree_view_new_with_model(GTK_TREE_MODEL(plsGameList));
    gtk_tree_view_set_headers_clickable(GTK_TREE_VIEW(pwGameList), FALSE);
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(pwGameList)), GTK_SELECTION_NONE);
    gtk_tree_view_set_fixed_height_mode(GTK_TREE_VIEW(pwGameList), TRUE);

    renderer = gtk_cell_renderer_text_new();
    g_object_set(renderer, "ypad", 0, NULL);
    gtk_cell_renderer_set_alignment(renderer, 1.0, 0.5);
    column = gtk_tree_view_column_new_with_attributes(_("#"), renderer, "text", GL_COL_MOVE_NUMBER, NULL);
    gtk_tree_view_column_set_alignment(column, 1.0);
    gtk_tree_view_column_set_sizing(column, GTK_TREE_VIEW_COLUMN_FIXED);
    gtk_tree_view_append_column(GTK_TREE_VIEW(pwGameList), column);

    for (i = 0; i < 2; i++) {
        renderer = gtk_cell_renderer_text_new();
        g_object_set(renderer, "ypad", 0, NULL);
        column = gtk_tree_view_column_new();
        g_object_set_data(G_OBJECT(column), "player", &player[i]);
#if GTK_CHECK_VERSION(3,0,0)
        /* move text with a fixed width, the mark (dot) right after it, then a filler that takes the
         * rest of the cell: so the dots of all rows are in one line, close to the moves */
        {
            PangoLayout *pl = gtk_widget_create_pango_layout(pwGameList, "55: 24/14 23/18(2) 13/8 6/1*");
            PangoRectangle pr;

            pango_layout_get_pixel_extents(pl, NULL, &pr);
            g_object_unref(pl);
            g_object_set(renderer, "ellipsize", PANGO_ELLIPSIZE_END, NULL);
            gtk_cell_renderer_set_fixed_size(renderer, pr.width + 8 + 40, -1);     /* + gap before the mark */
        }
        gtk_tree_view_column_pack_start(column, renderer, FALSE);
        gtk_tree_view_column_set_cell_data_func(column, renderer, RenderMoveString, NULL, NULL);

        renderer = gtk_cell_renderer_pixbuf_new();
        /* same width for every mark (dot + badge), so nothing is cut off */
        g_object_set(renderer, "xalign", 0.0, "xpad", 6, NULL);
        gtk_cell_renderer_set_fixed_size(renderer, 58, 16);     /* the widest mark is 43 px, xpad counts too */
        gtk_tree_view_column_pack_start(column, renderer, FALSE);
        gtk_tree_view_column_set_cell_data_func(column, renderer, RenderMark, NULL, NULL);

        renderer = gtk_cell_renderer_text_new();
        gtk_tree_view_column_pack_start(column, renderer, TRUE);
        gtk_tree_view_column_set_cell_data_func(column, renderer, RenderFiller, NULL, NULL);
#else
        gtk_tree_view_column_pack_start(column, renderer, TRUE);
        gtk_tree_view_column_set_cell_data_func(column, renderer, RenderMoveString, NULL, NULL);
#endif
        gtk_tree_view_column_set_sizing(column, GTK_TREE_VIEW_COLUMN_FIXED);
        gtk_tree_view_column_set_expand(column, TRUE);
        gtk_tree_view_append_column(GTK_TREE_VIEW(pwGameList), column);
    }

    GL_SetNames();

    layout = gtk_widget_create_pango_layout(pwGameList, "9999");   /* wide enough for the bigger font of the style sheet */
    pango_layout_get_pixel_extents(layout, NULL, &logical_rect);
    g_object_unref(layout);
    nMaxWidth = logical_rect.width;
    gtk_tree_view_column_set_fixed_width(gtk_tree_view_get_column(GTK_TREE_VIEW(pwGameList), 0), nMaxWidth + 8);

    layout = gtk_widget_create_pango_layout(pwGameList, " (set board AAAAAAAAAAAAAA)");
    pango_layout_get_pixel_extents(layout, NULL, &logical_rect);
    g_object_unref(layout);
    nMaxWidth = logical_rect.width;
    gtk_tree_view_column_set_fixed_width(gtk_tree_view_get_column(GTK_TREE_VIEW(pwGameList), 1), nMaxWidth - 22);
    gtk_tree_view_column_set_fixed_width(gtk_tree_view_get_column(GTK_TREE_VIEW(pwGameList), 2), nMaxWidth - 22);

    g_signal_connect(G_OBJECT(pwGameList), "cursor-changed", G_CALLBACK(GameListSelectRow), NULL);
    g_signal_connect(G_OBJECT(pwGameList), "key-press-event", G_CALLBACK(GameListKeyPress), NULL);
#if GTK_CHECK_VERSION(3,0,0)
    /* Set up styles after the widget's base GtkStyleContext has been created */
    g_signal_connect(G_OBJECT(pwGameList), "style-updated", G_CALLBACK(CreateStyles), NULL);
#else
    CreateStyles(pwGameList, NULL);
#endif

    return pwGameList;
}

static void
AddStyle(GtkStyle ** ppsComb, GtkStyle * psNew)
{
    if (!*ppsComb) {
        *ppsComb = psNew;
        g_object_ref(*ppsComb);
    } else {
        GtkStyle *old = *ppsComb;
        GtkStyle *copy = gtk_style_copy(old);

        UpdateStyle(copy, psNew, psGameList);
#if GTK_CHECK_VERSION(3,0,0)
        StoreCombinedStyle(copy, old, psNew, psGameList);
#endif
        g_object_unref(old);
        *ppsComb = copy;
    }
}

static void
SetCellStyle(GtkTreeIter * iter, int fPlayer, moverecord * pmr)
{
    GtkStyle *pStyle = NULL;


    if (fStyledGamelist) {
        /* (no bold / italic text for a very lucky / unlucky roll any more: the luck is shown in the analysis card) */
        if (pmr->n.stMove == SKILL_DOUBTFUL)
            AddStyle(&pStyle, psChequerErrors[SKILL_DOUBTFUL]);
        if (pmr->stCube == SKILL_DOUBTFUL)
            AddStyle(&pStyle, psCubeErrors[SKILL_DOUBTFUL]);

        if (pmr->n.stMove == SKILL_BAD)
            AddStyle(&pStyle, psChequerErrors[SKILL_BAD]);
        if (pmr->stCube == SKILL_BAD)
            AddStyle(&pStyle, psCubeErrors[SKILL_BAD]);

        if (pmr->n.stMove == SKILL_VERYBAD)
            AddStyle(&pStyle, psChequerErrors[SKILL_VERYBAD]);
        if (pmr->stCube == SKILL_VERYBAD)
            AddStyle(&pStyle, psCubeErrors[SKILL_VERYBAD]);

        if (pmr->mt == MOVE_NORMAL && pmr->n.nGood >= 1 && pmr->n.nGood <= 2)
            AddStyle(&pStyle, psGoodMoves[pmr->n.nGood - 1]);
    }

    if (!pStyle) {
        pStyle = psGameList;
        g_object_ref(pStyle);
    }

    gtk_list_store_set(plsGameList, iter, GL_COL_STYLE_0 + fPlayer, pStyle, -1);
    g_object_unref(pStyle);
}

#if GTK_CHECK_VERSION(3,0,0)
/* Text of a move in the game record (Shark look): the dice are not shown ("63: 8/2* 5/2" reads "8/2* 5/2"), the
 * analysis card shows them; a roll without a legal move reads "No move". */
static const char *
GL_MoveString(moverecord * pmr, int *pPlayer)
{
    const char *pch = GetMoveString(pmr, pPlayer, FALSE);

    if (pch && pmr->mt == MOVE_NORMAL) {
        pch += 4;               /* skip "63: " */
        if (!*pch)
            return _("No move");
    }
    return pch;
}
#endif

/* Add a moverecord to the game list window.  NOTE: This function must be
 * called _before_ applying the moverecord, so it can be displayed
 * correctly. */
extern void
GTKAddMoveRecord(moverecord * pmr)
{
    moverecord *apmr[2] = { NULL, NULL };
    gboolean fCombined = TRUE;
    int fPlayer, moveNum = 0;
    GtkTreeIter iter;
#if GTK_CHECK_VERSION(3,0,0)
    /* no "?!" text in the list any more: the mark (dot) shows the quality of the move */
    const char *pch = GL_MoveString(pmr, &fPlayer);
#else
    const char *pch = GetMoveString(pmr, &fPlayer, TRUE);
#endif
    if (!pch)
        return;

    if (gtk_tree_model_get_iter_first(GTK_TREE_MODEL(plsGameList), &iter)) {
        GtkTreeIter next = iter;
        while (gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &next))
            iter = next;

        gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_NUMBER, &moveNum, GL_COL_MOVE_RECORD_0,
                           &apmr[0], GL_COL_MOVE_RECORD_1, &apmr[1], GL_COL_COMBINED, &fCombined, -1);
    }

    if (fCombined || apmr[1] || (fPlayer != 1 && apmr[0])) {
        /* Add new row */
        gtk_list_store_append(plsGameList, &iter);
        ++moveNum;
    }

    if (fPlayer == -1) {
        fCombined = TRUE;
        fPlayer = 0;
    } else
        fCombined = FALSE;

    gtk_list_store_set(plsGameList, &iter, GL_COL_MOVE_NUMBER, moveNum, GL_COL_MOVE_STRING_0 + fPlayer, pch,
                       GL_COL_MOVE_RECORD_0 + fPlayer, pmr, GL_COL_COMBINED, fCombined, -1);

    SetCellStyle(&iter, fPlayer, pmr);
}


/* Select a moverecord as the "current" one.  NOTE: This function must be
 * called _after_ applying the moverecord. */
extern void
GTKSetMoveRecord(moverecord * pmr)
{

    /* highlighted row/col in game record */
    static GtkTreePath *path = NULL;
    static int fPlayer = -1;

    GtkTreeIter iter;
    moverecord *apmr[2];
    gboolean iterValid, lastRow = FALSE;

    ToolbarEditStop(TRUE);      /* the game moved on: the position editor (if open) is left */
    /* Avoid lots of screen updates */
    if (!frozen)
        SetAnnotation(pmr);

#ifdef UNDEF
    {
        GtkWidget *pwWin = GetPanelWidget(WINDOW_HINT);
        if (pwWin) {
            hintdata *phd = g_object_get_data(G_OBJECT(pwWin), "user_data");
            phd->fButtonsValid = FALSE;
            CheckHintButtons(phd);
        }
    }
#endif

    if (path && fPlayer != -1) {
        moverecord *pmrLast = NULL;
        if (gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, path)) {
            gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                               GL_COL_MOVE_RECORD_1, &apmr[1], -1);
            pmrLast = apmr[fPlayer];
            if (pmrLast)
                SetCellStyle(&iter, fPlayer, pmrLast);
            else
                gtk_list_store_set(plsGameList, &iter, GL_COL_STYLE_0 + fPlayer, psGameList, -1);
        }
    }

    if (path)
        gtk_tree_path_free(path);
    path = NULL;
    fPlayer = -1;

    if (!pmr)
        return;

    if (pmr == plGame->plNext->p) {
        g_assert(pmr->mt == MOVE_GAMEINFO);
        path = gtk_tree_path_new_first();

        if (plGame->plNext->plNext->p) {
            moverecord *pmrNext = plGame->plNext->plNext->p;

            if (pmrNext->mt == MOVE_NORMAL && pmrNext->fPlayer == 1)
                fPlayer = 1;
            else
                fPlayer = 0;
        } else
            fPlayer = 0;
    } else {
        iterValid = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(plsGameList), &iter);
        while (iterValid) {
            gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                               GL_COL_MOVE_RECORD_1, &apmr[1], -1);
            if (apmr[1] == pmr) {
                fPlayer = 1;
                break;
            } else if (apmr[0] == pmr) {
                fPlayer = 0;
                break;
            }
            iterValid = gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &iter);
        }

        if (iterValid) {
            path = gtk_tree_model_get_path(GTK_TREE_MODEL(plsGameList), &iter);
            lastRow = !gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &iter);
            gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, path);
        }

        if (path && !(pmr->mt == MOVE_SETDICE && lastRow)) {
            do {
                if (++fPlayer > 1) {
                    fPlayer = 0;
                    gtk_tree_path_next(path);
                    iterValid = gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &iter);
                }

                if (iterValid) {
                    GtkTreeIter tmpIter = iter;
                    lastRow = !gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &tmpIter);
                    gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                                       GL_COL_MOVE_RECORD_1, &apmr[1], -1);
                }
            } while (iterValid && !lastRow && !apmr[fPlayer]);

            if (!iterValid) {
                int *moveIndex = gtk_tree_path_get_indices(path);
                gtk_list_store_append(plsGameList, &iter);
                gtk_list_store_set(plsGameList, &iter, GL_COL_MOVE_NUMBER, *moveIndex + 1, -1);
            }
        }
    }

    /* Highlight current move */
    if (path && gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, path)) {
        gtk_list_store_set(plsGameList, &iter, GL_COL_STYLE_0 + fPlayer, psCurrent, -1);
        gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(pwGameList), path, NULL, TRUE, 0.8f, 0.5f);
        /* remember the row: the analysis card below is rebuilt after this and may change the height of the list,
         * so GL_ScrollToCurrent() scrolls once more when the new size is known */
        if (pathCurrentRow)
            gtk_tree_path_free(pathCurrentRow);
        pathCurrentRow = gtk_tree_path_copy(path);
    }
}

/* keep the current move visible: scroll only when it is (partly) outside the list */
extern void
GL_ScrollToCurrent(void)
{
    GtkTreeIter iter;

    if (pwGameList && pathCurrentRow && gtk_tree_model_get_iter(GTK_TREE_MODEL(plsGameList), &iter, pathCurrentRow))
        gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(pwGameList), pathCurrentRow, NULL, FALSE, 0.0f, 0.0f);
}

extern void
GTKPopMoveRecord(moverecord * const pmr)
{
    GtkTreeIter iter;
    gboolean iterValid, recordFound = FALSE;
    moverecord *apmr[2];

    iterValid = gtk_tree_model_get_iter_first(GTK_TREE_MODEL(plsGameList), &iter);
    while (iterValid) {
        gtk_tree_model_get(GTK_TREE_MODEL(plsGameList), &iter, GL_COL_MOVE_RECORD_0, &apmr[0],
                           GL_COL_MOVE_RECORD_1, &apmr[1], -1);
        if (apmr[0] == pmr || recordFound) {
            /* the left column matches; delete the row */
            iterValid = gtk_list_store_remove(plsGameList, &iter);
            recordFound = TRUE;
        } else if (apmr[1] == pmr) {
            /* the right column matches; delete that column only */
            gtk_list_store_set(plsGameList, &iter, GL_COL_MOVE_STRING_1, NULL,
                               GL_COL_MOVE_RECORD_1, NULL, GL_COL_STYLE_1, NULL, -1);
            iterValid = gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &iter);
            recordFound = TRUE;
        } else
            iterValid = gtk_tree_model_iter_next(GTK_TREE_MODEL(plsGameList), &iter);
    }
}
