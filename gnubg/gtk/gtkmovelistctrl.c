/*lint -e818 */
/*
 * Copyright (C) 2005-2009 Jon Kinsey <jonkinsey@gmail.com>
 * Copyright (C) 2009-2018 the AUTHORS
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
 *
 * $Id: gtkmovelistctrl.c,v 1.32 2022/02/06 16:22:01 plm Exp $
 */

#include "config.h"
#include "gtk/gtklocdefs.h"

#include "gtk/gtkgame.h"
#include "gtkmovelistctrl.h"
#include "format.h"
#include "drawboard.h"
#include "analysis.h"

GdkColor wlCol;

static void custom_cell_renderer_movelist_init(CustomCellRendererMovelist * cellrendererprogress, gpointer g_class);
static void custom_cell_renderer_movelist_class_init(CustomCellRendererMovelistClass * klass, gpointer class_data);
static void custom_cell_renderer_movelist_set_property(GObject * object,
                                                       guint param_id, const GValue * value, GParamSpec * pspec);
static void custom_cell_renderer_movelist_finalize(GObject * gobject);

/* These functions are the heart of our custom cell renderer: */
static void custom_cell_renderer_movelist_get_size(GtkCellRenderer * cell,
                                                   GtkWidget * widget,
                                                   gtk_locdef_cell_area * cell_area,
                                                   gint * x_offset, gint * y_offset, gint * width, gint * height);

static void custom_cell_renderer_movelist_render(GtkCellRenderer * cell,
                                                 cairo_t * cr,
                                                 GtkWidget * widget,
                                                 const GdkRectangle * background_area,
                                                 const GdkRectangle * cell_area, GtkCellRendererState flags);

#if ! GTK_CHECK_VERSION(3,0,0)
static void custom_cell_renderer_movelist_render_window(GtkCellRenderer * cell,
                                                        GdkWindow * window,
                                                        GtkWidget * widget,
                                                        GdkRectangle * background_area,
                                                        GdkRectangle * cell_area,
                                                        GdkRectangle * expose_area, GtkCellRendererState flags);
#endif

static gpointer parent_class;

/***************************************************************************
 *
 *  custom_cell_renderer_movelist_get_type: here we register our type with
 *                                          the GObject type system if we
 *                                          haven't done so yet. Everything
 *                                          else is done in the callbacks.
 *
 ***************************************************************************/

static GType
custom_cell_renderer_movelist_get_type(void)
{
    static GType cell_progress_type = 0;

    if (cell_progress_type)
        return cell_progress_type;

    {
        static const GTypeInfo cell_progress_info = {
            sizeof(CustomCellRendererMovelistClass),
            NULL,               /* base_init */
            NULL,               /* base_finalize */
            (GClassInitFunc) custom_cell_renderer_movelist_class_init,
            NULL,               /* class_finalize */
            NULL,               /* class_data */
            sizeof(CustomCellRendererMovelist),
            0,                  /* n_preallocs */
            (GInstanceInitFunc) custom_cell_renderer_movelist_init,
            NULL
        };

        /* Derive from GtkCellRenderer */
        cell_progress_type = g_type_register_static(GTK_TYPE_CELL_RENDERER,
                                                    "CustomCellRendererMovelist", &cell_progress_info, (GTypeFlags) 0);
    }

    return cell_progress_type;
}


/***************************************************************************
 *
 *  custom_cell_renderer_movelist_init: set some default properties of the
 *                                      parent (GtkCellRenderer).
 *
 ***************************************************************************/

static void
custom_cell_renderer_movelist_init(CustomCellRendererMovelist * cellrendererprogress, gpointer UNUSED(g_class))
{
    gtk_cell_renderer_set_padding(GTK_CELL_RENDERER(cellrendererprogress), 0, 0);
    g_object_set(GTK_CELL_RENDERER(cellrendererprogress), "mode", (int) GTK_CELL_RENDERER_MODE_INERT, NULL);
}


/***************************************************************************
 *
 *  custom_cell_renderer_movelist_class_init:
 *
 *  set up our own get_property and set_property functions, and
 *  override the parent's functions that we need to implement.
 *  And make our new "percentage" property known to the type system.
 *  If you want cells that can be activated on their own (ie. not
 *  just the whole row selected) or cells that are editable, you
 *  will need to override 'activate' and 'start_editing' as well.
 *
 ***************************************************************************/

static void
custom_cell_renderer_movelist_class_init(CustomCellRendererMovelistClass * klass, gpointer UNUSED(class_data))
{
    GtkCellRendererClass *cell_class = GTK_CELL_RENDERER_CLASS(klass);
    GObjectClass *object_class = G_OBJECT_CLASS(klass);

    parent_class = g_type_class_peek_parent(klass);
    object_class->finalize = custom_cell_renderer_movelist_finalize;

    /* Hook up functions to set and get our
     *   custom cell renderer properties */
    object_class->get_property = NULL;
    object_class->set_property = custom_cell_renderer_movelist_set_property;

    /* Override the two crucial functions that are the heart
     *   of a cell renderer in the parent class */
    cell_class->get_size = custom_cell_renderer_movelist_get_size;
#if GTK_CHECK_VERSION(3,0,0)
    cell_class->render = custom_cell_renderer_movelist_render;
#else
    cell_class->render = custom_cell_renderer_movelist_render_window;
#endif

    /* Install our very own properties */
    g_object_class_install_property(object_class, 1,
                                    g_param_spec_pointer("movelist",
                                                         (_("Move List")), (_("The move list entry")), G_PARAM_WRITABLE));

    g_object_class_install_property(object_class, 2,
                                    g_param_spec_int("rank",
                                                     (_("Rank")), (_("The moves rank")), -1, 1000000, 0, G_PARAM_WRITABLE));
}


/***************************************************************************
 *
 *  custom_cell_renderer_movelist_finalize: free any resources here
 *
 ***************************************************************************/

static void
custom_cell_renderer_movelist_finalize(GObject * object)
{
    /*
     * CustomCellRendererMovelist *cellrendererprogress = CUSTOM_CELL_RENDERER_MOVELIST(object);
     */

    /* Free any dynamically allocated resources here */

    (*G_OBJECT_CLASS(parent_class)->finalize) (object);
}

/* Not needed
 * static void
 * custom_cell_renderer_movelist_get_property (GObject    *object,
 * guint       param_id,
 * GValue     *value,
 * GParamSpec *pspec)
 * {
 * CustomCellRendererMovelist  *cellprogress = CUSTOM_CELL_RENDERER_MOVELIST(object);
 * g_assert(param_id == 1);
 * 
 * g_value_set_pointer(value, cellprogress->pml);
 * }
 */
static void
custom_cell_renderer_movelist_set_property(GObject * object,
                                           guint param_id, const GValue * value, GParamSpec * UNUSED(pspec))
{
    CustomCellRendererMovelist *cellprogress = CUSTOM_CELL_RENDERER_MOVELIST(object);
    if (param_id == 1)
        cellprogress->pml = g_value_get_pointer(value);
    else
        cellprogress->rank = (unsigned) g_value_get_int(value);
}

/***************************************************************************
 *
 *  custom_cell_renderer_movelist_new: return a new cell renderer instance
 *
 ***************************************************************************/

GtkCellRenderer *
custom_cell_renderer_movelist_new(void)
{
    return g_object_new(CUSTOM_TYPE_CELL_RENDERER_MOVELIST, NULL);
}


/***************************************************************************
 *
 *  custom_cell_renderer_movelist_get_size: calculate the size of our cell
 *                                          Padding and alignment properties
 *                                          of parent are largely ignored...
 *
 ***************************************************************************/

/* Look of a candidate move in the analysis card (right panel redesign):
 *
 *   (n)  13/8 6/5                          (-0.051)
 *        * 54.6% (G 18.0% B 1.4%)
 *
 * (n) is the rank (a ring around it for the move the player made), the notation is bold on the
 * left, the equity (best move) or the difference to the best (others) is on the right.  The round mark
 * in the second line shows the move's rating (best green star, minor mistake yellow "?!", mistake
 * orange "?", blunder red "??", otherwise a grey dot); a great or brilliant move gets its blue "!" or
 * teal "!!" mark to the right of the star.
 * Only the percentages of the player who is moving are shown. */

#define ROW_PAD 8
#define SCALE_MAIN 1.12
#define SCALE_SMALL 0.88

static int fontheight = -1, _s_h1, _s_h2;

extern void
custom_cell_renderer_invalidate_size(void)
{
    fontheight = -1;
}

static PangoLayout *
make_layout(GtkWidget * widget, double scale, gboolean bold)
{
    PangoLayout *layout = gtk_widget_create_pango_layout(widget, NULL);
    PangoAttrList *al = pango_attr_list_new();

    pango_attr_list_insert(al, pango_attr_scale_new(scale));
    if (bold)
        pango_attr_list_insert(al, pango_attr_weight_new(PANGO_WEIGHT_BOLD));
    pango_layout_set_attributes(layout, al);
    pango_attr_list_unref(al);
    return layout;
}

static void
set_colour(cairo_t * cr, const char *sz)
{
    GdkRGBA c;

    if (gdk_rgba_parse(&c, sz))
        gdk_cairo_set_source_rgba(cr, &c);
}

/* copy of sz without leading and trailing blanks */
static const char *
trimmed(const char *sz, char *buf, size_t size)
{
    size_t n;

    while (*sz == ' ')
        sz++;
    g_strlcpy(buf, sz, size);
    n = strlen(buf);
    while (n > 0 && buf[n - 1] == ' ')
        buf[--n] = 0;
    return buf;
}

static void
text_at(cairo_t * cr, PangoLayout * layout, const char *sz, double x, double y)
{
    pango_layout_set_text(layout, sz, -1);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
}

static int
text_width(PangoLayout * layout, const char *sz)
{
    int w, h;

    pango_layout_set_text(layout, sz, -1);
    pango_layout_get_pixel_size(layout, &w, &h);
    return w;
}

/* The one colour table of all rating marks (see gtkgame.h): 0 plain, 1 best, 2 great, 3 brilliant, 4 minor mistake,
 * 5 mistake, 6 blunder.  Great and brilliant are the chess.com blue and teal. */
const char *
GTKRatingMarkColour(int mark)
{
    static const char *const asz[7] = {
        "#D3D1C7", "#2FB365", "#749BBF", "#26C2A3", "#F2D13A", "#F08A24", "#E03B3B"
    };

    return asz[mark < 0 || mark > 6 ? 0 : mark];
}

/* A round mark of radius r around (cx, cy): a coloured disc with a white symbol (a star for the best move, "!" "!!"
 * "?!" "?" "??" for the others); mark 0 is only a small grey dot. */
void
GTKRatingMarkDraw(cairo_t * cr, double cx, double cy, double r, int mark)
{
    static const char *const aszSym[7] = { "", "", "!", "!!", "?!", "?", "??" };
    GdkRGBA c;

    if (mark < 0 || mark > 6)
        mark = 0;
    gdk_rgba_parse(&c, GTKRatingMarkColour(mark));
    gdk_cairo_set_source_rgba(cr, &c);
    cairo_new_sub_path(cr);
    cairo_arc(cr, cx, cy, mark == 0 ? r * 0.65 : r, 0, 2 * G_PI);
    cairo_fill(cr);

    if (mark == 0)
        return;
    if (mark == 1) {
        int i;

        cairo_set_source_rgb(cr, 1, 1, 1);
        for (i = 0; i < 10; i++) {
            const double a = -G_PI / 2 + i * G_PI / 5, rr = (i % 2 ? 0.28 : 0.62) * r;

            if (i == 0)
                cairo_move_to(cr, cx + rr * cos(a), cy + rr * sin(a));
            else
                cairo_line_to(cr, cx + rr * cos(a), cy + rr * sin(a));
        }
        cairo_close_path(cr);
        cairo_fill(cr);
    } else {
        cairo_text_extents_t te;
        const char *sym = aszSym[mark];

        if (mark == 4)
            cairo_set_source_rgb(cr, 0.24, 0.20, 0.0);      /* dark text on the yellow */
        else
            cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, strlen(sym) > 1 ? r * 1.3 : r * 1.55);
        cairo_text_extents(cr, sym, &te);
        cairo_move_to(cr, cx - te.width / 2 - te.x_bearing, cy - te.height / 2 - te.y_bearing);
        cairo_show_text(cr, sym);
    }
}

/* the mark (0 plain, 1 best, 4 minor mistake, 5 mistake, 6 blunder) of a candidate move, from the loss against the best */
static int
CandidateMark(unsigned int rank, const move * pm)
{
    float diff = pm->rScore - rBest;

    if (rank == 1 || diff > -0.0005f)
        return 1;
    switch (Skill(diff)) {
    case SKILL_VERYBAD:
        return 6;
    case SKILL_BAD:
        return 5;
    case SKILL_DOUBTFUL:
        return 4;
    default:
        return 0;
    }
}

/* colour of the dot (and of the arrows on the board) for a candidate move, from the loss against the best */
const char *
MoveRatingColour(unsigned int rank, const move * pm)
{
    return GTKRatingMarkColour(CandidateMark(rank, pm));
}

static void
measure_sizes(GtkWidget * widget)
{
    PangoLayout *layout = make_layout(widget, SCALE_MAIN, FALSE);
    int w;

    pango_layout_set_text(layout, "0", -1);
    pango_layout_get_pixel_size(layout, &w, &_s_h1);
    g_object_unref(layout);
    layout = make_layout(widget, SCALE_SMALL, FALSE);
    pango_layout_set_text(layout, "0", -1);
    pango_layout_get_pixel_size(layout, &w, &_s_h2);
    g_object_unref(layout);
    fontheight = _s_h1;
}

static void
custom_cell_renderer_movelist_get_size(GtkCellRenderer * cell,
                                       GtkWidget * widget,
                                       gtk_locdef_cell_area * cell_area,
                                       gint * x_offset, gint * y_offset, gint * width, gint * height)
{
    gint calc_width, calc_height;
    gfloat xalign, yalign;

    gtk_cell_renderer_get_alignment(cell, &xalign, &yalign);

    if (fontheight == -1)
        measure_sizes(widget);

    calc_width = 300;
    calc_height = _s_h1 + _s_h2 + 3 + 2 * ROW_PAD;

    if (width)
        *width = calc_width;

    if (height)
        *height = calc_height;

    if (cell_area) {
        if (x_offset) {
            *x_offset = (int) (xalign * (gfloat) (cell_area->width - calc_width));
            *x_offset = MAX(*x_offset, 0);
        }

        if (y_offset) {
            *y_offset = (int) (yalign * (gfloat) (cell_area->height - calc_height));
            *y_offset = MAX(*y_offset, 0);
        }
    }
}


/***************************************************************************
 *
 *  custom_cell_renderer_movelist_render: crucial - do the rendering.
 *
 ***************************************************************************/

static void
custom_cell_renderer_movelist_render(GtkCellRenderer * cell,
                                     cairo_t * cr,
                                     GtkWidget * widget,
                                     const GdkRectangle * background_area,
                                     const GdkRectangle * cell_area, GtkCellRendererState flags)
{
    CustomCellRendererMovelist *cellprogress = CUSTOM_CELL_RENDERER_MOVELIST(cell);
    hintdata *phd = g_object_get_data(G_OBJECT(widget), "hintdata");
    const move *pm = cellprogress->pml;
    PangoLayout *lMain, *lNum, *lSmall;
    cubeinfo ci;
    char buf[100], buf2[100];
    double x0, xr, y1, y2, xmv, xt, cx, cy;
    int w, rankKnown, played, selected, nGood;
    const float *ar = pm->arEvalMove;

    if (fontheight == -1)
        measure_sizes(widget);

    GetMatchStateCubeInfo(&ci, &ms);
    rankKnown = cellprogress->rank > 0 && cellprogress->rank < 100000;
    played = phd && phd->piHighlight && rankKnown && cellprogress->rank - 1 == *phd->piHighlight;
    selected = (flags & GTK_CELL_RENDERER_SELECTED) != 0;
    nGood = (played && phd->pmr) ? phd->pmr->n.nGood : 0;

    lMain = make_layout(widget, SCALE_MAIN, TRUE);
    lNum = make_layout(widget, SCALE_MAIN, FALSE);
    lSmall = make_layout(widget, SCALE_SMALL, FALSE);

    /* background: white, a pale wash for the move that was played, a stronger one when selected */
    set_colour(cr, selected ? "#042C53" : played ? "#CCE0F4" : "#FFFFFF");
    cairo_rectangle(cr, background_area->x, background_area->y, background_area->width, background_area->height);
    cairo_fill(cr);
    if (played) {
        set_colour(cr, selected ? "#85B7EB" : "#185FA5");
        cairo_rectangle(cr, background_area->x, background_area->y, 3, background_area->height);
        cairo_fill(cr);
    }
    set_colour(cr, selected ? "#0C447C" : "#DCE9F7");
    cairo_rectangle(cr, background_area->x, background_area->y + background_area->height - 1,
                    background_area->width, 1);
    cairo_fill(cr);

    x0 = cell_area->x + 10;
    xr = cell_area->x + cell_area->width - 10;
    y1 = cell_area->y + ROW_PAD;
    y2 = y1 + _s_h1 + 3;

    /* rank, in a ring for the move that was played */
    if (rankKnown)
        sprintf(buf, "%u", cellprogress->rank);
    else
        strcpy(buf, "?");
    cx = x0 + 11;
    cy = y1 + _s_h1 / 2.0;
    if (played) {
        set_colour(cr, selected ? "#B5D4F4" : "#185FA5");
        cairo_set_line_width(cr, 1.5);
        cairo_arc(cr, cx, cy, 11, 0, 2 * G_PI);
        cairo_stroke(cr);
    }
    set_colour(cr, selected ? "#B5D4F4" : played ? "#185FA5" : "#5F7A94");
    w = text_width(played ? lMain : lNum, buf);
    text_at(cr, played ? lMain : lNum, buf, cx - w / 2.0, y1);

    /* the move, in bold */
    xmv = x0 + 22 + 10;
    set_colour(cr, selected ? "#FFFFFF" : "#042C53");
    text_at(cr, lMain, FormatMove(buf, msBoard(), pm->anMove), xmv, y1);

    /* equity of the best move, difference to it for the others, on the right */
    if (cellprogress->rank == 1) {
        trimmed(OutputEquity(pm->rScore, &ci, TRUE), buf, sizeof buf);
        set_colour(cr, selected ? "#FFFFFF" : "#042C53");
        w = text_width(lMain, buf);
        text_at(cr, lMain, buf, xr - w, y1);
    } else {
        trimmed(OutputEquityDiff(pm->rScore, rBest, &ci), buf2, sizeof buf2);
        g_snprintf(buf, sizeof buf, "(%s)", buf2);
        set_colour(cr, selected ? "#B5D4F4" : "#5F7A94");
        w = text_width(lNum, buf);
        text_at(cr, lNum, buf, xr - w, y1);
    }
    if (pm->cmark) {            /* marked for a later rollout */
        set_colour(cr, selected ? "#85B7EB" : "#185FA5");
        text_at(cr, lMain, "+", xr - w - 18, y1);
    }

    /* second line: dot in the rating colour, badge for great / brilliant, percentages of the mover */
    /* the rating mark (best = star, errors as rated); a great / brilliant move gets its own mark to the right of the star */
    GTKRatingMarkDraw(cr, xmv + 8, y2 + _s_h2 / 2.0, 8, CandidateMark(cellprogress->rank, pm));
    xt = xmv + 24;
    if (nGood == 1 || nGood == 2) {
        GTKRatingMarkDraw(cr, xt + 8, y2 + _s_h2 / 2.0, 8, nGood == 1 ? 2 : 3);
        xt += 24;
    }
    g_snprintf(buf, sizeof buf, "%.1f%% (G %.1f%% B %.1f%%)",
               100.0f * ar[OUTPUT_WIN], 100.0f * ar[OUTPUT_WINGAMMON], 100.0f * ar[OUTPUT_WINBACKGAMMON]);
    set_colour(cr, selected ? "#B5D4F4" : "#5F7A94");
    text_at(cr, lSmall, buf, xt, y2);

    g_object_unref(lMain);
    g_object_unref(lNum);
    g_object_unref(lSmall);
}

#if ! GTK_CHECK_VERSION(3,0,0)
static void
custom_cell_renderer_movelist_render_window(GtkCellRenderer * cell,
                                            GdkWindow * window,
                                            GtkWidget * widget,
                                            GdkRectangle * background_area,
                                            GdkRectangle * cell_area,
                                            GdkRectangle * expose_area, GtkCellRendererState flags)
{
    cairo_t *cr;

    cr = gdk_cairo_create(window);
    if (expose_area) {
        cairo_rectangle(cr, expose_area->x, expose_area->y, expose_area->width, expose_area->height);
        cairo_clip(cr);
    }

    custom_cell_renderer_movelist_render(cell, cr, widget, background_area, cell_area, flags);
    cairo_destroy(cr);
}
#endif
