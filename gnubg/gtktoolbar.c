/*
 * Copyright (C) 2003 Joern Thyssen <jth@gnubg.org>
 * Copyright (C) 2003-2025 the AUTHORS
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
#include "gtk/gtklocdefs.h"

#include <stdlib.h>

#include <gtk/gtk.h>

#include <stdio.h>
#include <string.h>
#include <glib.h>

#include "backgammon.h"
#include "gtktoolbar.h"
#include "gtk/gtkboard.h"
#include "gtk/gtkgame.h"
#include "gtk/gtkfile.h"
#include "drawboard.h"
#include "renderprefs.h"
#include "gnubgstock.h"

typedef struct {

    GtkWidget *pwNew;           /* button for "New" */
    GtkWidget *pwOpen;          /* button for "Open" */
    GtkWidget *pwSave;          /* button for "Double" */
    GtkWidget *pwDouble;
    GtkWidget *pwTake;          /* button for "Take" */
    GtkWidget *pwDrop;          /* button for "Drop" */
    GtkWidget *pwResign;        /* button for "Resign" */
    GtkWidget *pwEndGame;       /* button for "play game" */
    GtkWidget *pwHint;          /* button for "Hint" */

    GtkWidget *pwPrevMarked;    /* button for "Previous Marked" */
    GtkWidget *pwPrevCMarked;   /* button for "Previous CMarked" */
    GtkWidget *pwPrev;          /* button for "Previous Roll" */
    GtkWidget *pwPrevGame;      /* button for "Previous Game" */
    GtkWidget *pwNextGame;      /* button for "Next Game" */
    GtkWidget *pwNext;          /* button for "Next Roll" */
    GtkWidget *pwNextCMarked;   /* button for "Next CMarked" */
    GtkWidget *pwNextMarked;    /* button for "Next Marked" */

    GtkWidget *pwReset;         /* button for "Reset" */
    GtkWidget *pwAnalyzeCurrent;        /* button for "Analyze Current" */
    GtkWidget *pwAnalyzeFile;	/* button for "Analyze File" */
    GtkWidget *pwEdit;          /* button for "Edit" */
    GtkWidget *pwButtonClockwise;       /* button for clockwise */
    GtkWidget *pwPanel;         /* toggle button "Panel" (collapses the right panel) */
    GtkWidget *pwNav[3];        /* tool items Home, Statistics, Settings: shown only in the analysis layout */
    GtkWidget *pwMore;          /* tool item "More": shown only in the analysis layout (Edit position there) */

} toolbarwidget;

#if GTK_CHECK_VERSION(3,0,0)
static void
ButtonClicked(GtkWidget * UNUSED(pw), char *sz)
{

    UserCommand(sz);
}

static void
ButtonClickedYesNo(GtkWidget * UNUSED(pw), char *sz)
{

    if (ms.fResigned) {
        UserCommand(!strcmp(sz, "yes") ? "accept" : "decline");
        return;
    }

    if (ms.fDoubled) {
        UserCommand(!strcmp(sz, "yes") ? "take" : "drop");
        return;
    }

}

static void
button_set_style(GtkBin *btn, int style)
{
    GtkWidget *stack = g_object_get_data(G_OBJECT(btn), "stored_icon");
    GtkWidget *lbl = g_object_get_data(G_OBJECT(btn), "stored_label");

    if (!stack || !lbl)
        return;

    if (style == 0) {
        gtk_widget_show(stack);
        gtk_widget_hide(lbl);
    } else if (style == 1) {
        gtk_widget_hide(stack);
        gtk_widget_show(lbl);
    } else {
        gtk_widget_show(stack);
        gtk_widget_show(lbl);
    }
}

static void
toolbar_toggle_set_style(GtkToggleButton *pw, int style)
{
    GtkWidget *stack = g_object_get_data(G_OBJECT(pw), "toggle_stack");
    GtkWidget *lbl = g_object_get_data(G_OBJECT(pw), "toggle_label");

    /* a toggle button that was not made by toggle_button_from_images() (e.g. the Panel toggle) has neither: these
     * calls with NULL were the 6 Gtk-CRITICAL gtk_widget_show messages at program start */
    if (!stack || !lbl)
        return;

    if (style == 0) {
        gtk_widget_show(stack);
        gtk_widget_hide(lbl);
    } else if (style == 1) {
        gtk_widget_hide(stack);
        gtk_widget_show(lbl);
    } else {
        gtk_widget_show(stack);
        gtk_widget_show(lbl);
    }
}

static GtkToggleButton *
toggle_button_from_images(GtkWidget *pwImageOff, GtkWidget *pwImageOn, const char *label)
{
    g_return_val_if_fail(GTK_IS_WIDGET(pwImageOff), NULL);
    g_return_val_if_fail(GTK_IS_WIDGET(pwImageOn), NULL);

    GtkWidget **aapw = g_malloc(3 * sizeof(GtkWidget *));
    GtkWidget *pwm = gtk_stack_new();  // Assumed to be your own container widget
    GtkToggleButton *pw = GTK_TOGGLE_BUTTON(gtk_toggle_button_new());
    GtkWidget *pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *pwlabel = gtk_label_new(label);

    g_object_set_data(G_OBJECT(pw), "toggle_label", pwlabel);
    g_object_set_data(G_OBJECT(pw), "toggle_stack", pwm);

    // Pack images into the multiview container
    gtk_stack_add_named(GTK_STACK(pwm), pwImageOff, "off");
    gtk_stack_add_named(GTK_STACK(pwm), pwImageOn, "on");

    gtk_stack_set_visible_child_name(GTK_STACK(pwm), "off");

    // Compose vbox with image switcher and label
    gtk_box_pack_start(GTK_BOX(pwvbox), pwm, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwlabel, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(pw), pwvbox);

    // Set up toggle image array for later state switching
    aapw[0] = pwImageOff;
    aapw[1] = pwImageOn;
    aapw[2] = pwm;

    g_object_set_data_full(G_OBJECT(pw), "toggle_images", aapw, g_free);

    return pw;
}
#endif

#if 0	/* not (no longer? not yet?) used */
extern void
ToolbarSetAnalyzeCurrent(GtkWidget * pwToolbar, const int f)
{

    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar),
                                           "toolbarwidget");

    gtk_widget_set_sensitive(ptw->pwAnalyzeCurrent, f);
}

extern void
ToolbarSetAnalyzeFile(GtkWidget * pwToolbar, const int f)
{

    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar),
                                           "toolbarwidget");

    gtk_widget_set_sensitive(ptw->pwAnalyzeFile, f);
}
#endif

/* Show the state of the right panel on the "Panel" button (does not trigger the button's handler) */
extern void
ToolbarSetPanelToggle(GtkWidget * pwToolbar, const int f)
{
    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");

    if (ptw && ptw->pwPanel && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ptw->pwPanel)) != (f != 0))
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ptw->pwPanel), f != 0);
}

/* Analysis layout: Undo, Hint, Resign and Save are of no use when a match is over or a file is open, so they are
 * hidden, and Home, Game Review and Settings (the left menu is hidden then) take their place. */
extern void
ToolbarSetReviewMode(GtkWidget * pwToolbar, const int f)
{
    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");
    GtkWidget *apwPlay[3], *pw;
    int i;

    if (!ptw)
        return;
    /* (the Undo button of the toolbar is gone: Undo is a button on the board, and Ctrl+Z) */
    apwPlay[0] = ptw->pwHint;
    apwPlay[1] = ptw->pwResign;
    apwPlay[2] = ptw->pwSave;
    for (i = 0; i < 3; i++) {
        pw = apwPlay[i];
        if (pw) {
            gtk_widget_set_no_show_all(pw, TRUE);
            gtk_widget_set_visible(pw, !f);
        }
    }
    for (i = 0; i < 3; i++)
        if (ptw->pwNav[i])
            gtk_widget_set_visible(ptw->pwNav[i], f);
    if (ptw->pwMore)
        gtk_widget_set_visible(ptw->pwMore, f);
}

extern void
ToolbarSetPlaying(GtkWidget * pwToolbar, const int f)
{

    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar),
                                           "toolbarwidget");

    gtk_widget_set_sensitive(ptw->pwReset, f);

}

extern void
ToolbarSetClockwise(GtkWidget * pwToolbar, const int f)
{

    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar),
                                           "toolbarwidget");

#if GTK_CHECK_VERSION(3,0,0)
  if (ptw && ptw->pwButtonClockwise)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ptw->pwButtonClockwise), f);
#else
    gtk_toggle_tool_button_set_active(GTK_TOGGLE_TOOL_BUTTON(ptw->pwButtonClockwise), f);
#endif
}

#if GTK_CHECK_VERSION(3,0,0)
extern void
ToggleClockwise(GtkToggleAction * action, gpointer UNUSED(user_data))
{
    int f = gtk_toggle_action_get_active(action);

    if (fClockwise != f) {
        gchar *sz = g_strdup_printf("set clockwise %s", f ? "on" : "off");
        UserCommand(sz);
        g_free(sz);
        UserCommand("save settings");
    }
}

static void
ToolbarToggleClockwise(GtkWidget * pw, toolbarwidget * UNUSED(ptw))
{
    GtkWidget **aapw = (GtkWidget **) g_object_get_data(G_OBJECT(pw), "toggle_images");
    gboolean f = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pw));

    // Show the right image
    if (aapw) {
        gtk_widget_set_visible(aapw[0], !f); // OFF (anti-clockwise)
        gtk_widget_set_visible(aapw[1], f);  // ON (clockwise)
    }

    inCallback = TRUE;

    GtkWidget *menu_item = gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/PlayClockwise");
    if (GTK_IS_CHECK_MENU_ITEM(menu_item))
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(menu_item), f);

    inCallback = FALSE;

    if (fClockwise != f) {
        gchar *sz = g_strdup_printf("set clockwise %s", f ? "on" : "off");
        UserCommand(sz);
        g_free(sz);
        UserCommand("save settings");
    }

    fClockwise = f; // <- be sure to store the new state
}
#else
extern void
ToggleClockwise(GtkToggleAction * action, gpointer UNUSED(user_data))
{
    int f = gtk_toggle_action_get_active(action);
    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");
    GtkWidget *img =
        gtk_image_new_from_stock(f ? GNUBG_STOCK_CLOCKWISE : GNUBG_STOCK_ANTI_CLOCKWISE, GTK_ICON_SIZE_SMALL_TOOLBAR);
    gtk_widget_show(img);
    gtk_tool_button_set_icon_widget(GTK_TOOL_BUTTON(ptw->pwButtonClockwise), img);

    if (fClockwise != f) {

        gchar *sz = g_strdup_printf("set clockwise %s", f ? "on" : "off");
        UserCommand(sz);
        g_free(sz);
        UserCommand("save settings");
    }
}
#endif

static int editing = FALSE;

#if GTK_CHECK_VERSION(3,0,0)
/* Enter edit mode (when not in it), or leave it, back to the game as it was (when in it). */
extern void
click_edit(void)
{
    if (!inCallback) {
        toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");

        if (editing)
            ToolbarEditStop(TRUE);
        else if (ptw && ptw->pwEdit)
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ptw->pwEdit), TRUE);
    }
}

/* Leave edit mode from the code (the panel's "Back to the game", other windows, navigation, a new match).
 * fRestore: show the game again as it was; FALSE when the caller shows something else next. */
extern void
ToolbarEditStop(int fRestore)
{
    toolbarwidget *ptw;
    BoardData *pbd;

    if (!editing)
        return;
    ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");
    pbd = BOARD(pwBoard)->board_data;
    editing = FALSE;
    if (ptw && ptw->pwEdit) {
        /* untick the toggle (and with it the item in the More menu) without running ToggleEdit again */
        g_signal_handlers_block_by_func(G_OBJECT(ptw->pwEdit), (gpointer) G_CALLBACK(ToggleEdit), NULL);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ptw->pwEdit), FALSE);
        g_signal_handlers_unblock_by_func(G_OBJECT(ptw->pwEdit), (gpointer) G_CALLBACK(ToggleEdit), NULL);
    }
    board_edit_leave(pbd, fRestore);
}

extern void
ToggleEdit(GtkWidget *widget, gpointer UNUSED(user_data))
{
    BoardData *pbd = BOARD(pwBoard)->board_data;
    gboolean active = FALSE;

    if (GTK_IS_TOGGLE_BUTTON(widget))
        active = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget));
    else if (GTK_IS_CHECK_MENU_ITEM(widget))
        active = gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(widget));

    if (active) {
        if (editing)
            return;
        if (ms.gs == GAME_NONE)
            edit_new(nDefaultLength);
        GTKUndo();
        editing = TRUE;
        board_edit_enter(pbd);
    } else if (editing) {
        editing = FALSE;
        board_edit_leave(pbd, TRUE);        /* back to the game, exactly as it was */
    }
}
#else
extern void
click_edit(void)
{
    if (!inCallback) {
        GtkAction *editstatus = gtk_ui_manager_get_action(puim, "/MainMenu/EditMenu/EditPosition");
        gtk_toggle_action_set_active(GTK_TOGGLE_ACTION(editstatus), !gtk_toggle_action_get_active(GTK_TOGGLE_ACTION(editstatus)));
    }
}

extern void
ToggleEdit(GtkToggleAction * action, gpointer UNUSED(user_data))
{
    BoardData *pbd = BOARD(pwBoard)->board_data;

    if (gtk_toggle_action_get_active(GTK_TOGGLE_ACTION(action))) {
        if (ms.gs == GAME_NONE)
            edit_new(nDefaultLength);
        /* Undo any partial move that may have been made when
         * entering edit mode, should be done before editing is true */
        GTKUndo();
        editing = TRUE;
        board_edit_enter(pbd);
    } else {
        editing = FALSE;
        board_edit_leave(pbd, TRUE);
    }
}
#endif

extern int
ToolbarIsEditing(GtkWidget * UNUSED(pwToolbar))
{
    return editing;
}

extern toolbarcontrol
ToolbarUpdate(GtkWidget * pwToolbar,
              const matchstate * pms, const DiceShown diceShown, const int fComputerTurn, const int fPlaying)
{

    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar),
                                           "toolbarwidget");
    toolbarcontrol c;
    int fEdit = ToolbarIsEditing(pwToolbar);

    g_assert(ptw);

    c = C_NONE;

    if (diceShown <= DICE_BELOW_BOARD)
        c = C_ROLLDOUBLE;

    if (pms->fDoubled)
        c = C_TAKEDROP;

    if (pms->fResigned)
        c = C_AGREEDECLINE;

    if (fComputerTurn)
        c = C_PLAY;

    if (fEdit || !fPlaying)
        c = C_NONE;

    /* We want to disable some buttons particularly when we are in the middle
       of running an analysis in the background => we use !fAnalysisRunning */

    gtk_widget_set_sensitive(ptw->pwTake, (c == C_TAKEDROP || c == C_AGREEDECLINE) && !fAnalysisRunning );
    gtk_widget_set_sensitive(ptw->pwDrop, (c == C_TAKEDROP || c == C_AGREEDECLINE) && !fAnalysisRunning );
    gtk_widget_set_sensitive(ptw->pwDouble, ((c == C_TAKEDROP && !pms->nMatchTo) || c == C_ROLLDOUBLE) && !fAnalysisRunning );

    gtk_widget_set_sensitive(ptw->pwSave, FALSE);       /* the invisible placeholder never reacts */
    gtk_widget_set_sensitive(ptw->pwResign, fPlaying && !fEdit && !fAnalysisRunning);
    gtk_widget_set_sensitive(ptw->pwHint, fPlaying && !fEdit && !fAnalysisRunning);

    gtk_widget_set_sensitive(ptw->pwPrevMarked, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwPrevCMarked, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwPrev, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwPrevGame, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwNextGame, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwNext, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwNextCMarked, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwNextMarked, fPlaying && !fEdit);

    gtk_widget_set_sensitive(ptw->pwEndGame, fPlaying && !fEdit);
    gtk_widget_set_sensitive(ptw->pwEdit, !fAnalysisRunning);
    gtk_widget_set_sensitive(ptw->pwOpen, !fAnalysisRunning);
    gtk_widget_set_sensitive(ptw->pwReset, !fAnalysisRunning);
    gtk_widget_set_sensitive(ptw->pwAnalyzeCurrent, plGame != NULL && !fAnalysisRunning);

    return c;
}

#if GTK_CHECK_VERSION(3,0,0)
static GtkWidget *
ToolbarAddButton(GtkToolbar *pwToolbar, char *icon_name, char *label, const char *tooltip,
                 GCallback callback, void *data)
{
    GtkToolItem *btn = gtk_tool_button_new(NULL, label);
    GtkWidget *pwImage = gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_LARGE_TOOLBAR);
    GtkWidget *pwLabel = gtk_label_new(label);
    GtkWidget *pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    g_object_set_data(G_OBJECT(btn), "stored_label", (gpointer)pwLabel);
    g_object_set_data(G_OBJECT(btn), "stored_icon", (gpointer)pwImage);

    if (!btn) {
        g_warning("Failed to create GtkToolButton");
        return NULL;
    }

    // Compose vbox with image and label
    gtk_box_pack_start(GTK_BOX(pwvbox), pwImage, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(pwvbox), pwLabel, FALSE, FALSE, 0);

    gtk_tool_button_set_label_widget(GTK_TOOL_BUTTON(btn), pwvbox);

    gtk_tool_item_set_is_important(btn, TRUE);

    gtk_widget_set_tooltip_text(GTK_WIDGET(btn), tooltip);
    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar), btn, -1);

    if (callback)
        g_signal_connect(G_OBJECT(btn), "clicked", callback, data);

    return GTK_WIDGET(btn);
}

/*
 * These buttons are always icons, regardless of user setting. They
 * should convert to text out of necessity when overflowed into a
 * menu.
 */
static GtkWidget *
ToolbarAddIconButton(
    GtkToolbar *pwToolbar, gchar *icon_name, gchar *label, const char *tooltip,
    GCallback callback, void *data)
{
    GtkWidget *pwImage = gtk_image_new_from_icon_name(icon_name, GTK_ICON_SIZE_LARGE_TOOLBAR);
    GtkToolItem *btn = gtk_tool_button_new(pwImage, label);

    if (!btn) {
        g_warning("Failed to create GtkToolButton");
        return NULL;
    }

    g_object_set_data(G_OBJECT(btn), "always_icon", GINT_TO_POINTER(TRUE));

    gtk_tool_button_set_use_underline(GTK_TOOL_BUTTON(btn), FALSE);
    gtk_tool_button_set_label_widget(GTK_TOOL_BUTTON(btn), NULL);
    gtk_tool_item_set_homogeneous(btn, FALSE);

    gtk_tool_item_set_tooltip_text(btn, tooltip);
    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar), btn, -1);

    if (callback) {
        g_signal_connect(btn, "clicked", callback, data);
    }

    return GTK_WIDGET(btn);
}

static GtkWidget *
ToolbarAddWidget(GtkToolbar *pwToolbar, GtkWidget *pWidget, const char *tooltip)
{
    if (!GTK_IS_WIDGET(pWidget)) {
        g_warning("Invalid widget passed to ToolbarAddWidget");
        return NULL;
    }

    GtkToolItem *tool_item = gtk_tool_item_new();
    gtk_container_add(GTK_CONTAINER(tool_item), pWidget);
    gtk_widget_set_tooltip_text(pWidget, tooltip);
    gtk_toolbar_insert(pwToolbar, tool_item, -1);

    return GTK_WIDGET(tool_item);
}

static void
ToolbarAddSeparator(GtkToolbar * pwToolbar)
{
    GtkToolItem *sep = gtk_separator_tool_item_new();
    gtk_separator_tool_item_set_draw(GTK_SEPARATOR_TOOL_ITEM(sep), TRUE);
    gtk_tool_item_set_expand(sep, FALSE);
    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar), sep, -1);
    gtk_widget_show(GTK_WIDGET(sep));
}

/* Hide a toolbar item for good. The item (and the widget inside it) still exists, so code that
 * changes its state keeps working. */
static void
ToolbarHideItem(GtkWidget * pw)
{
    if (!pw)
        return;
    if (!GTK_IS_TOOL_ITEM(pw))
        pw = gtk_widget_get_ancestor(pw, GTK_TYPE_TOOL_ITEM);
    if (pw) {
        gtk_widget_set_no_show_all(pw, TRUE);
        gtk_widget_hide(pw);
    }
}

/* The main buttons (Hint, Resign, Save) stand over the middle of the board: the spring before them gets the width
 * that puts their centre over the centre of the board. Runs when the toolbar or the board changes size (left menu or
 * right panel opens or closes, the window is resized). The toolbar sometimes keeps the old width of the spring when
 * the request changed while it was being resized itself, so the result is checked and asked for again. */
static void ToolbarRecentre(GtkWidget * pwtb, GdkRectangle * alloc, gpointer p);

static gboolean fRecentreQueued = FALSE;

static gboolean
ToolbarRecentreIdle(gpointer pwtb)
{
    fRecentreQueued = FALSE;
    ToolbarRecentre(GTK_WIDGET(pwtb), NULL, NULL);
    return G_SOURCE_REMOVE;
}

/* the board changed size: look again once the layout has settled (not inside its size allocation) */
static void
BoardResizedRecentre(GtkWidget * UNUSED(pw), GdkRectangle * UNUSED(alloc), gpointer pwtb)
{
    if (!fRecentreQueued) {
        fRecentreQueued = TRUE;
        g_idle_add(ToolbarRecentreIdle, pwtb);
    }
}

static void
ToolbarRecentre(GtkWidget * pwtb, GdkRectangle * UNUSED(alloc), gpointer UNUSED(p))
{
    static gboolean fHooked = FALSE;
    static int nRetry = 0;
    toolbarwidget *ptw = (toolbarwidget *) g_object_get_data(G_OBJECT(pwtb), "toolbarwidget");
    GtkWidget *spring = (GtkWidget *) g_object_get_data(G_OBJECT(pwtb), "spring-left");
    gint x0, x1, xs, xb, cur, want, wGroup;
    GtkAllocation a;

    if (!ptw || !spring || !pwBoard || !gtk_widget_get_realized(pwBoard) || !gtk_widget_get_visible(ptw->pwHint)
        || !gtk_widget_get_visible(ptw->pwResign))
        return;
    if (!fHooked) {             /* the board changes size without the toolbar noticing (right panel) */
        g_signal_connect(BOARD(pwBoard)->board_data->drawing_area, "size-allocate",
                         G_CALLBACK(BoardResizedRecentre), pwtb);
        fHooked = TRUE;
    }
    gtk_widget_get_allocation(ptw->pwResign, &a);
    if (a.width <= 1 || !gtk_widget_translate_coordinates(ptw->pwHint, pwtb, 0, 0, &x0, NULL)
        || !gtk_widget_translate_coordinates(ptw->pwResign, pwtb, a.width, 0, &x1, NULL)
        || !gtk_widget_translate_coordinates(spring, pwtb, 0, 0, &xs, NULL))
        return;
    {
        GtkWidget *pwDraw = BOARD(pwBoard)->board_data->drawing_area;   /* the picture of the board itself */

        gtk_widget_get_allocation(pwDraw, &a);
        if (!gtk_widget_translate_coordinates(pwDraw, pwtb, a.width / 2, 0, &xb, NULL))
            return;
    }
    wGroup = x1 - x0;
    want = xb - wGroup / 2 - xs;
    if (want < 0)
        want = 0;
    gtk_widget_get_size_request(spring, &cur, NULL);
    gtk_tool_item_set_expand(GTK_TOOL_ITEM(spring), FALSE);
    if (cur != want) {
        gtk_widget_set_size_request(spring, want, -1);
        gtk_widget_queue_resize(pwtb);
        nRetry = 0;
    } else {
        /* the toolbar sometimes keeps the old width of the spring when the request changed while it was being
         * resized itself (left menu opened or closed): ask again, a few times at most */
        GtkAllocation sa;

        gtk_widget_get_allocation(spring, &sa);
        if (sa.width != cur && nRetry < 6) {
            nRetry++;
            gtk_widget_queue_resize(GTK_WIDGET(spring));
            gtk_widget_queue_resize(pwtb);
        }
    }
}

static void
NavButtonClicked(GtkWidget * UNUSED(pw), gpointer data)
{
    GTKNavigate(GPOINTER_TO_INT(data));
}

static void
FilesOpenActivate(GtkMenuItem * UNUSED(item), gpointer UNUSED(data))
{
    GTKOpen(NULL, 0, NULL);
}

static void
FilesSaveActivate(GtkMenuItem * UNUSED(item), gpointer UNUSED(data))
{
    GTKSaveFile();
}

static void
FilesExportActivate(GtkMenuItem * UNUSED(item), gpointer UNUSED(data))
{
    GTKSave(NULL, 0, NULL);     /* the same dialog also offers the SHARK file; every other format is an export */
}

/* "Files" button of the analysis layout: Open, Save and Export in one drop-down list */
static GtkWidget *
ToolbarFilesButton(void)
{
    GtkWidget *menu = gtk_menu_new();
    GtkWidget *btn = gtk_menu_button_new();
    GtkWidget *item;
    GtkWidget *old;

    item = gtk_menu_item_new_with_label(_("Open..."));
    g_signal_connect(item, "activate", G_CALLBACK(FilesOpenActivate), NULL);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    item = gtk_menu_item_new_with_label(_("Save..."));
    g_signal_connect(item, "activate", G_CALLBACK(FilesSaveActivate), NULL);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    item = gtk_menu_item_new_with_label(_("Export..."));
    g_signal_connect(item, "activate", G_CALLBACK(FilesExportActivate), NULL);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    gtk_widget_show_all(menu);
    gtk_menu_button_set_popup(GTK_MENU_BUTTON(btn), menu);
    old = gtk_bin_get_child(GTK_BIN(btn));
    if (old)
        gtk_container_remove(GTK_CONTAINER(btn), old);
    gtk_container_add(GTK_CONTAINER(btn), gtk_label_new(_("Files")));
    gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
    gtk_widget_set_can_focus(btn, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-more-button");
    gtk_widget_show_all(btn);
    return btn;
}

static void
PanelButtonToggled(GtkToggleButton * pw, gpointer UNUSED(data))
{
    GTKSetPanelPaneOpen(gtk_toggle_button_get_active(pw));
}

static void
MoreRunAction(GtkMenuItem * UNUSED(item), gpointer szAction)
{
    GTKRunMainAction((const char *) szAction);
}

/* "More" menu at the far right of the toolbar: Edit position and Direction. The check items
 * are bound to the (hidden) toggle buttons, so state and sensitivity stay in sync. */
static void
ToolbarAddMoreMenu(GtkToolbar * pwToolbar, toolbarwidget * ptw)
{
    GtkWidget *menu = gtk_menu_new();
    GtkWidget *item;
    GtkWidget *more = gtk_menu_button_new();
    GtkToolItem *ti = gtk_tool_item_new();

    item = gtk_check_menu_item_new_with_label(_("Edit position"));
    g_object_bind_property(ptw->pwEdit, "active", item, "active", G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE);
    g_object_bind_property(ptw->pwEdit, "sensitive", item, "sensitive", G_BINDING_SYNC_CREATE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);

    item = gtk_check_menu_item_new_with_label(_("Direction: play clockwise"));
    g_object_bind_property(ptw->pwButtonClockwise, "active", item, "active",
                           G_BINDING_BIDIRECTIONAL | G_BINDING_SYNC_CREATE);
    g_object_bind_property(ptw->pwButtonClockwise, "sensitive", item, "sensitive", G_BINDING_SYNC_CREATE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);

    /* End Game: the computer plays the rest of the game for both sides */
    item = gtk_menu_item_new_with_label(_("End game"));
    g_signal_connect(item, "activate", G_CALLBACK(ButtonClicked), "end game");
    g_object_bind_property(ptw->pwEndGame, "sensitive", item, "sensitive", G_BINDING_SYNC_CREATE);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);

    /* Copy position (a small list) and Paste position; Ctrl+C, Ctrl+M, Ctrl+P and Ctrl+V still work */
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new());
    {
        static const struct {
            const char *label;
            const char *action;
        } aCopy[] = {
            { N_("Position ID"), "CopyPositionIDAction" },
            { N_("Match ID"), "CopyMatchIDAction" },
            { N_("Position and match ID"), "CopyGNUBGIDAction" },
            { N_("Position as text"), "CopyPosAsAsciiAction" },
            { N_("Position as HTML (BGonline)"), "CopyAsGammOnLineAction" }
        };
        GtkWidget *sub = gtk_menu_new();
        GtkWidget *copy = gtk_menu_item_new_with_label(_("Copy position"));
        size_t i;

        for (i = 0; i < G_N_ELEMENTS(aCopy); i++) {
            item = gtk_menu_item_new_with_label(gettext(aCopy[i].label));
            g_signal_connect(item, "activate", G_CALLBACK(MoreRunAction), (gpointer) aCopy[i].action);
            gtk_menu_shell_append(GTK_MENU_SHELL(sub), item);
        }
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(copy), sub);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), copy);

        item = gtk_menu_item_new_with_label(_("Paste position"));
        g_signal_connect(item, "activate", G_CALLBACK(MoreRunAction), (gpointer) "PasteIDAction");
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    }

    gtk_widget_show_all(menu);
    gtk_menu_button_set_popup(GTK_MENU_BUTTON(more), menu);
    {
        GtkWidget *old = gtk_bin_get_child(GTK_BIN(more));
        if (old)
            gtk_container_remove(GTK_CONTAINER(more), old);
    }
    gtk_container_add(GTK_CONTAINER(more), gtk_label_new(_("More")));
    gtk_style_context_add_class(gtk_widget_get_style_context(more), "gnubg-more-button");
    gtk_widget_set_tooltip_text(more, _("More commands"));
    gtk_widget_set_valign(more, GTK_ALIGN_CENTER);

    g_object_set_data(G_OBJECT(ti), "always_icon", GINT_TO_POINTER(TRUE));     /* skipped by the style code */
    gtk_container_add(GTK_CONTAINER(ti), more);
    gtk_widget_show_all(GTK_WIDGET(ti));
    gtk_toolbar_insert(pwToolbar, ti, -1);
    ptw->pwMore = GTK_WIDGET(ti);
    ToolbarHideItem(ptw->pwMore);       /* not during a match: Panel and Stop take its place (see ToolbarSetReviewMode) */

    /* "Panel" button after More: shows/hides the whole right panel (selected = panel open) */
    ptw->pwPanel = gtk_toggle_button_new_with_label(_("Panel"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ptw->pwPanel), TRUE);
    g_signal_connect(ptw->pwPanel, "toggled", G_CALLBACK(PanelButtonToggled), NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(ptw->pwPanel), "gnubg-more-button");
    gtk_widget_set_tooltip_text(ptw->pwPanel, _("Show or hide the right panel"));
    gtk_widget_set_valign(ptw->pwPanel, GTK_ALIGN_CENTER);
    ti = gtk_tool_item_new();
    g_object_set_data(G_OBJECT(ti), "always_icon", GINT_TO_POINTER(TRUE));
    gtk_widget_set_margin_end(GTK_WIDGET(ti), 8);       /* a little room between Panel and Stop */
    gtk_container_add(GTK_CONTAINER(ti), ptw->pwPanel);
    gtk_widget_show_all(GTK_WIDGET(ti));
    gtk_toolbar_insert(pwToolbar, ti, -1);
}
#endif

extern GtkWidget *
ToolbarNew(void)
{
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *vbox_toolbar;
    GtkToolItem *ti;
    GtkWidget *pwtb;
    toolbarwidget *ptw = g_new0(toolbarwidget, 1);

    vbox_toolbar = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    g_object_set_data_full(G_OBJECT(vbox_toolbar), "toolbarwidget", ptw, g_free);

    pwtb = gtk_toolbar_new();
    gtk_toolbar_set_icon_size(GTK_TOOLBAR(pwtb), GTK_ICON_SIZE_LARGE_TOOLBAR);

#if !GTK_CHECK_VERSION(3,0,0)
    g_object_set(gtk_settings_get_default(), "gtk-toolbar-style", GTK_TOOLBAR_BOTH, NULL);
#endif

    gtk_box_pack_start(GTK_BOX(vbox_toolbar), pwtb, FALSE, FALSE, 0);

    GtkIconTheme *theme = gtk_icon_theme_get_default();
    gtk_icon_theme_add_resource_path(theme, "/pixmaps/24x24/actions");

    /* New interface (step 2b): the main buttons come first: Undo, Hint, Resign, Save.
     * New, Open, Edit, Direction, Analyse and Analyse File are no longer shown here (New, Open and
     * the analysis commands stay in the menu bar; Edit and Direction are in the "More" menu).
     * The hidden buttons are still created because the rest of the program updates them. */
    /* Home, Game Review, Settings: only in the analysis layout (the left menu is hidden then) */
    {
        /* Home, Settings (GTKNavigate 0 and 2), then the Files drop-down; Game Review is a button above the board */
        const char *aszNav[2] = { N_("Home"), N_("Settings") };
        const int anNav[2] = { 0, 2 };
        int i;

        for (i = 0; i < 2; i++) {
            GtkWidget *btn = gtk_button_new_with_label(gettext(aszNav[i]));

            gtk_button_set_relief(GTK_BUTTON(btn), GTK_RELIEF_NONE);
            gtk_widget_set_can_focus(btn, FALSE);
            gtk_widget_show(btn);
            gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-more-button");
            g_signal_connect(btn, "clicked", G_CALLBACK(NavButtonClicked), GINT_TO_POINTER(anNav[i]));
            ptw->pwNav[i] = ToolbarAddWidget(GTK_TOOLBAR(pwtb), btn, i == 0 ? _("Back to the start screen") : "");
            ToolbarHideItem(ptw->pwNav[i]);
        }
        ptw->pwNav[2] = ToolbarAddWidget(GTK_TOOLBAR(pwtb), ToolbarFilesButton(), _("Open, save or export a file"));
        ToolbarHideItem(ptw->pwNav[2]);
    }

    /* an invisible spring before Undo / Hint / Resign / Save (and the one after them further down): the four
     * buttons stand in the middle of the window, near where the hand is while playing */
    ti = gtk_separator_tool_item_new();
    gtk_tool_item_set_expand(GTK_TOOL_ITEM(ti), TRUE);
    gtk_separator_tool_item_set_draw(GTK_SEPARATOR_TOOL_ITEM(ti), FALSE);
    gtk_toolbar_insert(GTK_TOOLBAR(pwtb), ti, -1);
    gtk_widget_show(GTK_WIDGET(ti));
    g_object_set_data(G_OBJECT(pwtb), "spring-left", ti);       /* ToolbarRecentre sets its width */

    ptw->pwReset = ToolbarAddButton(GTK_TOOLBAR(pwtb), "edit-undo", _("Undo"),
                                    _("Undo moves"), G_CALLBACK(GTKUndoUser), NULL);

    ptw->pwHint = ToolbarAddButton(GTK_TOOLBAR(pwtb), "hint_24", _("Hint"),
                                   _("Show the best moves or cube action"),
                                   G_CALLBACK(ButtonClicked), "hint");

    /* The Save button is gone from the match screen (a saved match always opens in the analysis layout, which has
     * Save in its Files menu; Ctrl+S stays). Resign took its place; the old Resign slot stays empty: an invisible,
     * inactive item of the same size (pwSave) keeps Hint and Resign where they were. */
    ptw->pwSave = ToolbarAddButton(GTK_TOOLBAR(pwtb), "resign_24", _("Resign"), NULL, NULL, NULL);
    gtk_widget_set_opacity(ptw->pwSave, 0.0);
    gtk_widget_set_has_tooltip(ptw->pwSave, FALSE);
    gtk_widget_set_can_focus(ptw->pwSave, FALSE);
    gtk_widget_set_sensitive(ptw->pwSave, FALSE);

    ptw->pwResign = ToolbarAddButton(GTK_TOOLBAR(pwtb), "resign_24", _("Resign"),
                                     _("Resign the current game"),
                                     G_CALLBACK(GTKResign), NULL);

    /* a little more room between the four buttons */
    {
        GtkWidget *apw[4] = { ptw->pwReset, ptw->pwHint, ptw->pwResign, ptw->pwSave };
        int i;

        for (i = 0; i < 4; i++) {
            gtk_widget_set_margin_start(apw[i], 6);
            gtk_widget_set_margin_end(apw[i], 6);
        }
    }

    /* Undo is a button on the board now (it appears when a checker has been moved); the item stays, hidden,
     * because the rest of the program sets its state */
    ToolbarHideItem(ptw->pwReset);

    ptw->pwTake = ToolbarAddButton(GTK_TOOLBAR(pwtb), "ok_24", _("Accept"),
                                   _("Take the offered cube or accept the offered resignation"),
                                   G_CALLBACK(ButtonClickedYesNo), "yes");

    ptw->pwDrop = ToolbarAddButton(GTK_TOOLBAR(pwtb), "cancel_24", _("Reject"),
                                   _("Drop the offered cube or decline the offered resignation"),
                                   G_CALLBACK(ButtonClickedYesNo), "no");

    ptw->pwDouble = ToolbarAddButton(GTK_TOOLBAR(pwtb), "double_24", _("Double"),
                                     _("Double or redouble(beaver)"),
                                     G_CALLBACK(ButtonClicked), "double");

    ptw->pwEndGame = ToolbarAddButton(GTK_TOOLBAR(pwtb), "runit_24", _("End Game"),
                                      _("Let the computer end the game"),
                                      G_CALLBACK(ButtonClicked), "end game");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwEndGame), FALSE);

    /* Accept / Reject / Double are now buttons ON the board (Roll, Double, Take, Pass), and End Game is in
     * the "More" menu; the toolbar items stay (hidden) because ToolbarUpdate sets their state. */
    ToolbarHideItem(ptw->pwTake);
    ToolbarHideItem(ptw->pwDrop);
    ToolbarHideItem(ptw->pwDouble);
    ToolbarHideItem(ptw->pwEndGame);

    /* hidden buttons (see above) */
    ptw->pwNew = ToolbarAddButton(GTK_TOOLBAR(pwtb), "document-new", _("New"),
                                  _("Start new game, match, session or position"),
                                  G_CALLBACK(GTKNew), NULL);
    ToolbarHideItem(ptw->pwNew);

    ptw->pwOpen = ToolbarAddButton(GTK_TOOLBAR(pwtb), "document-open", _("Open"),
                                   _("Open game, match, session or position"),
                                   G_CALLBACK(GTKOpen), NULL);
    ToolbarHideItem(ptw->pwOpen);

    ptw->pwEdit = GTK_WIDGET(
        toggle_button_from_images(gtk_image_new_from_icon_name("document-edit", GTK_ICON_SIZE_LARGE_TOOLBAR),
                                  gtk_image_new_from_icon_name("document-edit", GTK_ICON_SIZE_LARGE_TOOLBAR),
                                  _("Edit")));
    g_signal_connect(G_OBJECT(ptw->pwEdit), "toggled", G_CALLBACK(ToggleEdit), NULL);
    ToolbarHideItem(ToolbarAddWidget(GTK_TOOLBAR(pwtb), ptw->pwEdit, _("Toggle Edit Mode")));

    ptw->pwButtonClockwise = GTK_WIDGET(
        toggle_button_from_images(
            gtk_image_new_from_icon_name("anti_clockwise_24", GTK_ICON_SIZE_LARGE_TOOLBAR),
            gtk_image_new_from_icon_name("clockwise_24", GTK_ICON_SIZE_LARGE_TOOLBAR),
            _("Direction")));
    g_signal_connect(G_OBJECT(ptw->pwButtonClockwise), "toggled",
                     G_CALLBACK(ToolbarToggleClockwise), ptw);
    ToolbarHideItem(ToolbarAddWidget(GTK_TOOLBAR(pwtb), ptw->pwButtonClockwise, _("Reverse direction of play")));

    ptw->pwAnalyzeCurrent = ToolbarAddButton(GTK_TOOLBAR(pwtb), "system-run", _("Analyse"),
        _("Analyse current match (set default behaviour in Settings -> Analysis)"),
        G_CALLBACK(GTKAnalyzeCurrent), NULL);
    ToolbarHideItem(ptw->pwAnalyzeCurrent);

    ptw->pwAnalyzeFile = ToolbarAddButton(GTK_TOOLBAR(pwtb), "folder", _("Analyse File"),
        _("Analyze match from file (set default behaviour in Settings -> Analysis -> Analysis Buttons)"),
        G_CALLBACK(GTKAnalyzeFile), NULL);
    ToolbarHideItem(ptw->pwAnalyzeFile);

    ti = gtk_separator_tool_item_new();
    gtk_tool_item_set_expand(GTK_TOOL_ITEM(ti), TRUE);
    gtk_separator_tool_item_set_draw(GTK_SEPARATOR_TOOL_ITEM(ti), FALSE);
    gtk_toolbar_insert(GTK_TOOLBAR(pwtb), ti, -1);

    ptw->pwPrevMarked = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_prev_marked_24",
        _("Previous Marked"), _("Go to Previous Marked"),
        G_CALLBACK(ButtonClicked), "previous marked");
    ptw->pwPrevCMarked = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_prev_cmarked_24",
        _("Previous CMarked"), _("Go to Previous CMarked"),
        G_CALLBACK(ButtonClicked), "previous cmarked");
    ptw->pwPrev = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_prev_24",
        _("Previous Roll"), _("Go to Previous Roll"),
        G_CALLBACK(ButtonClicked), "previous roll");
    ptw->pwPrevGame = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_prev_game_24",
        _("Previous Game"), _("Go to Previous Game"),
        G_CALLBACK(ButtonClicked), "previous game");
    ptw->pwNextGame = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_next_game_24",
        _("Next Game"), _("Go to Next Game"),
        G_CALLBACK(ButtonClicked), "next game");
    ptw->pwNext = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_next_24",
        _("Next Roll"), _("Go to Next Roll"),
        G_CALLBACK(ButtonClicked), "next roll");
    ptw->pwNextCMarked = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_next_cmarked_24",
        _("Next CMarked"), _("Go to Next CMarked"),
        G_CALLBACK(ButtonClicked), "next cmarked");
    ptw->pwNextMarked = ToolbarAddIconButton(
        GTK_TOOLBAR(pwtb), "go_next_marked_24",
        _("Next Marked"), _("Go to Next Marked"),
        G_CALLBACK(ButtonClicked), "next marked");

    /* The navigation arrows are hidden (user's choice): the Moves list and the left/right arrow keys do
     * the same. The items still exist because ToolbarUpdate sets their sensitivity. */
    ToolbarHideItem(ptw->pwPrevMarked);
    ToolbarHideItem(ptw->pwPrevCMarked);
    ToolbarHideItem(ptw->pwPrev);
    ToolbarHideItem(ptw->pwPrevGame);
    ToolbarHideItem(ptw->pwNextGame);
    ToolbarHideItem(ptw->pwNext);
    ToolbarHideItem(ptw->pwNextCMarked);
    ToolbarHideItem(ptw->pwNextMarked);

    ToolbarAddMoreMenu(GTK_TOOLBAR(pwtb), ptw);

    g_object_set_data(G_OBJECT(pwtb), "toolbarwidget", ptw);
    g_object_set_data(G_OBJECT(pwtb), "vbox", vbox_toolbar);
    g_object_set_data(G_OBJECT(vbox_toolbar), "real_toolbar", pwtb);
    g_signal_connect(pwtb, "size-allocate", G_CALLBACK(ToolbarRecentre), NULL);

    gtk_widget_show(vbox_toolbar);
    gtk_widget_show(pwtb);

    return vbox_toolbar;
#else
    GtkWidget *pwtb;
    toolbarwidget *ptw = (toolbarwidget *) g_malloc(sizeof(toolbarwidget));

    pwtb = gtk_ui_manager_get_widget(puim, "/MainToolBar");
    g_object_set_data_full(G_OBJECT(pwtb), "toolbarwidget", ptw, g_free);
    gtk_toolbar_set_style(GTK_TOOLBAR(pwtb), GTK_TOOLBAR_BOTH);

    ptw->pwNew = gtk_ui_manager_get_widget(puim, "/MainToolBar/New");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwNew), TRUE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwNew), NULL);
    ptw->pwOpen = gtk_ui_manager_get_widget(puim, "/MainToolBar/Open");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwOpen), TRUE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwOpen), NULL);
    ptw->pwSave = gtk_ui_manager_get_widget(puim, "/MainToolBar/Save");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwSave), TRUE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwSave), NULL);
    ptw->pwTake = gtk_ui_manager_get_widget(puim, "/MainToolBar/Accept");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwTake), TRUE);
    ptw->pwDrop = gtk_ui_manager_get_widget(puim, "/MainToolBar/Reject");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwDrop), TRUE);
    ptw->pwDouble = gtk_ui_manager_get_widget(puim, "/MainToolBar/Double");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwDouble), TRUE);
    ptw->pwResign = gtk_ui_manager_get_widget(puim, "/MainToolBar/Resign");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwResign), TRUE);
    ptw->pwEndGame = gtk_ui_manager_get_widget(puim, "/MainToolBar/EndGame");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwEndGame), FALSE);
    ptw->pwReset = gtk_ui_manager_get_widget(puim, "/MainToolBar/Undo");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwReset), TRUE);
    ptw->pwAnalyzeCurrent = gtk_ui_manager_get_widget(puim, "/MainToolBar/Analyse");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwAnalyzeCurrent), TRUE);
    ptw->pwAnalyzeFile = gtk_ui_manager_get_widget(puim, "/MainToolBar/Analyse File");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwAnalyzeFile), TRUE);
    ptw->pwHint = gtk_ui_manager_get_widget(puim, "/MainToolBar/Hint");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwHint), TRUE);
    ptw->pwEdit = gtk_ui_manager_get_widget(puim, "/MainToolBar/EditPosition");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwEdit), TRUE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwEdit), NULL);
    ptw->pwButtonClockwise = gtk_ui_manager_get_widget(puim, "/MainToolBar/PlayClockwise");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwButtonClockwise), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwButtonClockwise), _("Direction"));
    ptw->pwPrevCMarked = gtk_ui_manager_get_widget(puim, "/MainToolBar/PreviousCMarkedMove");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwPrevCMarked), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwPrevCMarked), "");
    ptw->pwPrevMarked = gtk_ui_manager_get_widget(puim, "/MainToolBar/PreviousMarkedMove");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwPrevMarked), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwPrevMarked), "");
    ptw->pwPrevGame = gtk_ui_manager_get_widget(puim, "/MainToolBar/PreviousGame");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwPrevGame), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwPrevGame), "");
    ptw->pwPrev = gtk_ui_manager_get_widget(puim, "/MainToolBar/PreviousRoll");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwPrev), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwPrev), "");
    ptw->pwNextCMarked = gtk_ui_manager_get_widget(puim, "/MainToolBar/NextCMarkedMove");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwNextCMarked), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwNextCMarked), "");
    ptw->pwNextMarked = gtk_ui_manager_get_widget(puim, "/MainToolBar/NextMarkedMove");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwNextMarked), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwNextMarked), "");
    ptw->pwNextGame = gtk_ui_manager_get_widget(puim, "/MainToolBar/NextGame");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwNextGame), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwNextGame), "");
    ptw->pwNext = gtk_ui_manager_get_widget(puim, "/MainToolBar/NextRoll");
    gtk_tool_item_set_homogeneous(GTK_TOOL_ITEM(ptw->pwNext), FALSE);
    gtk_tool_button_set_label(GTK_TOOL_BUTTON(ptw->pwNext), "");

    return pwtb;
#endif
}

extern void
SetToolbarStyle(int value)
{
#if GTK_CHECK_VERSION(3,0,0)
    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");

    // Update toggle button image manually
    if (ptw && ptw->pwButtonClockwise) {
        GtkWidget **aapw = g_object_get_data(G_OBJECT(ptw->pwButtonClockwise), "toggle_images");
        if (aapw) {
            gtk_widget_set_visible(aapw[1], fClockwise);  // ON image
            gtk_widget_set_visible(aapw[0], !fClockwise); // OFF image
        }
    }

    GtkWidget *pwtb = g_object_get_data(G_OBJECT(pwToolbar), "real_toolbar");
    if (!GTK_IS_TOOLBAR(pwtb)) {
        g_warning("pwToolbar doesn't contain a GtkToolbar!");
        return;
    }

    int num = gtk_toolbar_get_n_items(GTK_TOOLBAR(pwtb));
    for (int i = 0; i < num; ++i) {
        GtkToolItem *item = gtk_toolbar_get_nth_item(GTK_TOOLBAR(pwtb), i);

        if (g_object_get_data(G_OBJECT(item), "always_icon")) {
            continue;
        }

        if (GTK_IS_TOOL_BUTTON(item)) {
            button_set_style(GTK_BIN(item), value);
            gtk_tool_item_set_is_important(GTK_TOOL_ITEM(item), TRUE);
        } else if (GTK_IS_TOOL_ITEM(item)) {
            GtkWidget *btn = gtk_bin_get_child(GTK_BIN(item));

            if (GTK_IS_TOGGLE_BUTTON(btn)) {
                toolbar_toggle_set_style(GTK_TOGGLE_BUTTON(btn), value);
            }
        }
    }

    if (value != nToolbarStyle) {
        nToolbarStyle = value;
        UserCommand("save settings");
    }

    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/IconsOnly")),
                                   (value == 0));
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/TextOnly")),
                                   (value == 1));
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/Both")),
                                   (value == 2));
#else
    toolbarwidget *ptw = g_object_get_data(G_OBJECT(pwToolbar), "toolbarwidget");
    GtkWidget *img = gtk_image_new_from_stock(fClockwise ? GNUBG_STOCK_CLOCKWISE : GNUBG_STOCK_ANTI_CLOCKWISE,
                                              GTK_ICON_SIZE_SMALL_TOOLBAR);
    gtk_widget_show(img);
    gtk_tool_button_set_icon_widget(GTK_TOOL_BUTTON(ptw->pwButtonClockwise), img);

    if (value != nToolbarStyle) {
        gtk_toolbar_set_style(GTK_TOOLBAR(pwToolbar), (GtkToolbarStyle) value);
        /* Resize handle box parent */
        gtk_widget_queue_resize(pwToolbar);
        nToolbarStyle = value;

        UserCommand("save settings");
    }

    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/IconsOnly")), (value == 0));
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/TextOnly")), (value == 1));
    gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/Both")), (value == 2));
#endif
}
