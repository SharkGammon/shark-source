/*
 * Copyright (C) 2003-2004 Joern Thyssen <jth@gnubg.org>
 * Copyright (C) 2003-2024 the AUTHORS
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

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <glib.h>

#include <gtk/gtk.h>

#include "backgammon.h"
#include "eval.h"
#include "dice.h"
#include "sharkbite.h"
#include "reroll.h"
#include "gtk/gtkgame.h"
#include "gtk/gtkchequer.h"
#include "gtk/gtkfile.h"
#include "gtk/gtkprefs.h"
#include "sound.h"
#include "drawboard.h"
#include "matchequity.h"
#include "format.h"
#include "gtk/gtkboard.h"
#include "renderprefs.h"
#include "gtk/gtkwindows.h"
#include "openurl.h"
#include "set.h"
#if defined(USE_BOARD3D)
#include "inc3d.h"
#endif
#include "multithread.h"
#include "gtkoptions.h"
#include "gtk/gtkrelational.h"

typedef struct {
    GtkWidget *pwNoteBook;
    GtkWidget *pwAutoBearoff;
    GtkWidget *pwAutoCrawford;
    GtkWidget *pwAutoEndGame;
    GtkWidget *pwAutoGame;
    GtkWidget *pwAutoMove;
    GtkWidget *pwAutoRoll;
    GtkWidget *pwTutor;
    GtkWidget *pwTutorCube;
    GtkWidget *pwTutorChequer;
    GtkWidget *pwTutorSkill;
    GtkAdjustment *padjCubeBeaver;
    GtkAdjustment *padjCubeAutomatic;
    GtkAdjustment *padjLength;
    GtkWidget *pwCubeUsecube;
    GtkWidget *pwCubeJacoby;
    GtkWidget *pwCubeInvert;
    // GtkWidget *pwKeyName;
    GtkWidget *pwGameClockwise;
    GtkWidget *apwVariations[NUM_VARIATIONS];
    GtkWidget *pwOutputMWC;
    GtkWidget *pwOutputGWC;
    GtkWidget *pwOutputMWCpst;
    GtkWidget *pwConfStart;
    GtkWidget *pwConfOverwrite;
    GtkWidget *apwDice[NUM_RNGS];
    GtkWidget *pwRngComboBox;
    GtkWidget *pwBeavers;
    GtkWidget *pwBeaversLabel;
    GtkWidget *pwAutomatic;
    GtkWidget *pwAutomaticLabel;
    GtkWidget *pwLoadMET;
    GtkWidget *pwSeed;
    GtkWidget *pwRecordGames;
    GtkWidget *pwDisplay;
    GtkAdjustment *padjCache;
    GtkAdjustment *padjDelay;
    GtkAdjustment *padjSeed;
    GtkAdjustment *padjThreads;
    GtkWidget *pwPriority[NUM_PRIORITY];
    GtkWidget *pwAutoSaveTime;
    GtkWidget *pwAutoSaveRollout;
    GtkWidget *pwAutoSaveAnalysis;
    GtkWidget *pwAutoSaveConfirmDelete;
    GtkWidget *pwIllegal;
    GtkWidget *pwUseDiceIcon;
    GtkWidget *pwShowIDs;
    GtkWidget *pwShowPips;
    GtkWidget *pwAnimateNone;
    GtkWidget *pwAnimateBlink;
    GtkWidget *pwAnimateSlide;
    GtkWidget *pwHigherDieFirst;
    GtkWidget *pwGrayEdit;
    GtkWidget *pwSetWindowPos;
    GtkWidget *pwDragTargetHelp;
    GtkAdjustment *padjSpeed;
    GtkWidget *pwCheat;
    GtkWidget *pwSharkBite;
    GtkWidget *pwReroll;
    GtkWidget *pwCheatRollBox;
    GtkWidget *apwCheatRoll[2];
    GtkWidget *pwGotoFirstGame;
    GtkWidget *pwGameListStyles;
    GtkWidget *pwMarkedSamePlayer;
    GtkWidget *pwDefaultSGFFolder;
    GtkWidget *pwDefaultImportFolder;
    GtkWidget *pwDefaultExportFolder;
    GtkWidget *pwWebBrowser;
    GtkAdjustment *padjDigits;
    GtkWidget *pwDigits;
    int fChanged;
} optionswidget;

typedef struct {
    char *Path;
} SoundDetail;

static SoundDetail soundDetails[NUM_SOUNDS];

static GtkWidget *soundFrame;
static GtkWidget *soundEnabled;
static GtkWidget *soundPath;
static GtkWidget *soundPathButton;
static GtkWidget *soundPlayButton;
static GtkWidget *soundAllDefaultButton;
static GtkWidget *soundDefaultButton;
static GtkWidget *soundBeepIllegal;
static GtkWidget *soundsEnabled;
static GtkWidget *soundList;
static GtkWidget *pwSoundCommand;
static gnubgsound selSound;
static int SoundSkipUpdate;
static int relPage, relPageActivated;

static GtkTreeIter selected_iter;
static GtkListStore *nameStore;

static void
AddKeyNameClicked(GtkButton * UNUSED(button), gpointer treeview)
{
    GtkTreeIter iter;
    char *keyName = GTKGetInput(_("Add key name"), _("Key Player Name:"), NULL);
    if (keyName) {
        // g_message("message=%s",keyName);
        if (AddKeyName(keyName)) {
            gtk_list_store_append(GTK_LIST_STORE(nameStore), &iter);
            gtk_list_store_set(GTK_LIST_STORE(nameStore), &iter, 0, keyName, -1);
            gtk_tree_selection_select_iter(gtk_tree_view_get_selection(GTK_TREE_VIEW(treeview)), &iter);
            selected_iter = iter;
        } else {
            outputerrf(_("there was a problem adding this key name"));
        }
        g_free(keyName);
    }
}

static char *
GetSelectedName(GtkTreeView * treeview)
{
    GtkTreeModel *model;
    char *keyName = NULL;
    GtkTreeSelection *sel = gtk_tree_view_get_selection(treeview);
    if (gtk_tree_selection_count_selected_rows(sel) != 1)
        return NULL;

    /* Sets selected_iter to the currently selected node: */
    gtk_tree_selection_get_selected(sel, &model, &selected_iter);

    /* Gets the value of the char* cell (in column 0) in the row
        referenced by selected_iter */
    gtk_tree_model_get(model, &selected_iter, 0, &keyName, -1);
    // g_message("GetSelectedName gives keyName=%s",keyName);
    return keyName;
}

static void
DeleteKeyNameClicked(GtkButton * UNUSED(button), gpointer treeview)
{
    char *keyName = GetSelectedName(GTK_TREE_VIEW(treeview));
    if (keyName) {
        if (DeleteKeyName(keyName)) {
            gtk_list_store_remove(GTK_LIST_STORE(nameStore), &selected_iter);
            // DisplayKeyNames();
        } else {
            outputerrf(_("there was a problem deleting this key name"));
        }
    }
}


extern void
GTKCommandEditKeyNames(GtkWidget * UNUSED(pw), GtkWidget * UNUSED(pwParent))
{
    GtkWidget *pwDialog;
    GtkWidget *pwMainHBox;
    GtkWidget *pwVBox;
    GtkWidget *hb1;
    GtkWidget *pwScrolled;
    GtkWidget *treeview;
    GtkWidget *addButton;
    GtkWidget *delButton;
    GtkCellRenderer *renderer;
    GtkTreeViewColumn *column;
    // GtkListStore *store;
    GtkTreeIter iter;

    pwScrolled = gtk_scrolled_window_new(NULL, NULL);

    pwDialog = GTKCreateDialog(_("Edit key player names"), DT_INFO, NULL, DIALOG_FLAG_MODAL | DIALOG_FLAG_CLOSEBUTTON, NULL, NULL);
    // pwDialog = GTKCreateDialog(_("Edit key player names"), DT_INFO, NULL, DIALOG_FLAG_MODAL, NULL, NULL);

#if GTK_CHECK_VERSION(3,0,0)
    pwMainHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwMainHBox = gtk_hbox_new(FALSE, 0);
#endif

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwMainHBox);

#if GTK_CHECK_VERSION(3,0,0)
    pwVBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVBox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwMainHBox), pwVBox, FALSE, FALSE, 0);

    //AddTitle(pwVBox, _("?"));

    /* create list store */
    nameStore = gtk_list_store_new(1, G_TYPE_STRING);


    for (int i = 0; i < keyNamesFirstEmpty; i++) {
        gtk_list_store_append(nameStore, &iter);
        gtk_list_store_set(nameStore, &iter, 0, keyNames[i], -1);
        // g_message("in DisplayKeyNames: %d->%s", i,keyNames[i]);
    }

    /* create tree view */
    treeview = gtk_tree_view_new_with_model(GTK_TREE_MODEL(nameStore));
    // g_object_unref(nameStore);
    renderer = gtk_cell_renderer_text_new();
    column = gtk_tree_view_column_new_with_attributes(_("Key Player Names"), renderer, "text", 0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(treeview), column);

    gtk_container_set_border_width(GTK_CONTAINER(pwVBox), 8);
    gtk_box_pack_start(GTK_BOX(pwVBox), pwScrolled, TRUE, TRUE, 0);
    gtk_widget_set_size_request(pwScrolled, 100, 200);	//-1);
#if GTK_CHECK_VERSION(3, 8, 0)
    gtk_container_add(GTK_CONTAINER(pwScrolled), treeview);
#else
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(pwScrolled), treeview);
#endif
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwScrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);

#if GTK_CHECK_VERSION(3,0,0)
    hb1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hb1 = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwVBox), hb1, FALSE, FALSE, 0);
    addButton = gtk_button_new_with_label(_("Add name"));
    g_signal_connect(addButton, "clicked", G_CALLBACK(AddKeyNameClicked), treeview);
    gtk_box_pack_start(GTK_BOX(hb1), addButton, FALSE, FALSE, 0);
    delButton = gtk_button_new_with_label(_("Delete name"));
    g_signal_connect(delButton, "clicked", G_CALLBACK(DeleteKeyNameClicked), treeview);
    gtk_box_pack_start(GTK_BOX(hb1), delButton, FALSE, FALSE, 4);

    GTKRunDialog(pwDialog);
}


static void
SeedChanged(GtkWidget * UNUSED(pw), int *pf)
{
    *pf = 1;
}

static void
UseCubeToggled(GtkWidget * UNUSED(pw), optionswidget * pow)
{
    gint n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwCubeUsecube));

    gtk_widget_set_sensitive(pow->pwCubeJacoby, n);
    gtk_widget_set_sensitive(pow->pwBeavers, n);
    gtk_widget_set_sensitive(pow->pwAutomatic, n);
    gtk_widget_set_sensitive(pow->pwBeaversLabel, n);
    gtk_widget_set_sensitive(pow->pwAutomaticLabel, n);
    gtk_widget_set_sensitive(pow->pwAutoCrawford, n);
}

static void
DiceToggled(GtkWidget * UNUSED(pw), optionswidget * pow)
{
    gint n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->apwDice[0]));
    gint m = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwCheat));
    gtk_widget_set_sensitive(pow->pwRngComboBox, n);
    gtk_widget_set_sensitive(pow->pwSeed, n);
    gtk_widget_set_sensitive(pow->pwCheatRollBox, m);
}

static void
TutorToggled(GtkWidget * UNUSED(pw), optionswidget * pow)
{
    gint n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwTutor));

    gtk_widget_set_sensitive(pow->pwTutorCube, n);
    gtk_widget_set_sensitive(pow->pwTutorChequer, n);
    gtk_widget_set_sensitive(pow->pwTutorSkill, n);
}

static void
ToggleAnimation(GtkWidget * pw, GtkWidget * pwSpeed)
{
    gtk_widget_set_sensitive(pwSpeed, !gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pw)));
}

static char *aszTutor[] = {
    N_("Minor mistake"), N_("Mistake"), N_("Blunder"), NULL
};

static void
SoundDefaultClicked(GtkWidget * UNUSED(widget), gpointer UNUSED(userdata))
{
    char *defaultSound = GetDefaultSoundFile(selSound);
    SoundSkipUpdate = TRUE;
    gtk_entry_set_text(GTK_ENTRY(soundPath), defaultSound);
    g_free(soundDetails[selSound].Path);
    soundDetails[selSound].Path = defaultSound;
}

static void
SoundAllDefaultClicked(GtkWidget * UNUSED(widget), gpointer UNUSED(userdata))
{
    gnubgsound i;

    for (i = (gnubgsound) 0; i < NUM_SOUNDS; i++) {
        g_free(soundDetails[i].Path);
        soundDetails[i].Path = GetDefaultSoundFile(i);
    }

    SoundDefaultClicked(NULL, NULL);
}


static void
SoundEnabledClicked(GtkWidget * UNUSED(widget), gpointer UNUSED(userdata))
{
    int enabled;
    if (!gtk_widget_get_realized(soundEnabled) || !gtk_widget_get_sensitive(soundEnabled))
        return;
    enabled = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(soundEnabled));
    gtk_widget_set_sensitive(soundPath, enabled);
    gtk_widget_set_sensitive(soundPathButton, enabled);
    gtk_widget_set_sensitive(soundPlayButton, enabled);
    gtk_widget_set_sensitive(soundDefaultButton, enabled);
    if (!enabled) {
        g_free(soundDetails[selSound].Path);
        soundDetails[selSound].Path = g_strdup("");
    } else if (!*soundDetails[selSound].Path)
        SoundDefaultClicked(0, 0);
}

static void
SoundGrabFocus(GtkWidget * UNUSED(pw), void *UNUSED(dummy))
{
    gtk_widget_grab_focus(soundList);
    SoundEnabledClicked(0, 0);
}

static void
SoundToggled(GtkWidget * UNUSED(pw), optionswidget * UNUSED(pow))
{
    int enabled = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(soundsEnabled));
    gtk_widget_set_sensitive(soundFrame, enabled);
    gtk_widget_set_sensitive(soundList, enabled);
    gtk_widget_set_sensitive(soundEnabled, enabled);
    gtk_widget_set_sensitive(soundPath, enabled);
    gtk_widget_set_sensitive(soundPathButton, enabled);
    gtk_widget_set_sensitive(soundPlayButton, enabled);
    gtk_widget_set_sensitive(soundDefaultButton, enabled);
    if (enabled)
        SoundGrabFocus(0, 0);
}

static void
SoundSelected(GtkTreeView * treeview, gpointer UNUSED(userdata))
{
    GtkTreePath *path;
    gtk_tree_view_get_cursor(GTK_TREE_VIEW(treeview), &path, NULL);
    selSound = (gnubgsound) gtk_tree_path_get_indices(path)[0];

    gtk_frame_set_label(GTK_FRAME(soundFrame), Q_(sound_description[selSound]));
    SoundSkipUpdate = TRUE;
    gtk_entry_set_text(GTK_ENTRY(soundPath), soundDetails[selSound].Path);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(soundEnabled), (*soundDetails[selSound].Path) ? TRUE : FALSE);
}

static void
SoundTidy(GtkWidget * UNUSED(pw), void *UNUSED(dummy))
{
    unsigned int i;

    for (i = 0; i < NUM_SOUNDS; i++) {  /* Tidy allocated memory */
        g_free(soundDetails[i].Path);
    }
}

static void
PathChanged(GtkWidget * widget, gpointer UNUSED(userdata))
{
    if (!SoundSkipUpdate) {
        g_free(soundDetails[selSound].Path);
        soundDetails[selSound].Path = gtk_editable_get_chars(GTK_EDITABLE(widget), 0, -1);
    } else
        SoundSkipUpdate = FALSE;
}

static void
SoundChangePathClicked(GtkWidget * UNUSED(widget), gpointer UNUSED(userdata))
{
    static char *lastSoundFolder = NULL;
    char *filename = GTKFileSelect(_("Select soundfile"), "*.wav", lastSoundFolder, NULL, GTK_FILE_CHOOSER_ACTION_OPEN);

    if (filename) {
        lastSoundFolder = g_path_get_dirname(filename);
        SoundSkipUpdate = TRUE;
        gtk_entry_set_text(GTK_ENTRY(soundPath), filename);
        g_free(soundDetails[selSound].Path);
        soundDetails[selSound].Path = filename;
    }
}

static void
SoundPlayClicked(GtkWidget * UNUSED(widget), gpointer UNUSED(userdata))
{
    playSoundFile(soundDetails[selSound].Path, TRUE);
}

static gchar *
CacheSizeString(GtkScale * UNUSED(scale), gdouble value)
{
    return g_strdup_printf("%iMB", GetCacheMB((int) value));
}

static void
append_game_options(optionswidget * pow)
{
    GtkWidget *pwvbox;
    GtkWidget *pwf;
    GtkWidget *pwb;
#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwp;
#endif
    unsigned int i;
    static char *aszVariationsTooltips[NUM_VARIATIONS] = {
        N_("Use standard backgammon starting position"),
        N_("Use Nick \"Nack\" Ballard's Nackgammon starting position with " "standard rules."),
        N_("Play 1-checker hypergammon (i.e., gammon and backgammons possible)"),
        N_("Play 2-checker hypergammon (i.e., gammon and backgammons possible)"),
        N_("Play 3-checker hypergammon (i.e., gammon and backgammons possible)")
    };

    /* Game options */

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvbox, gtk_label_new(_("Game")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Game")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    pow->pwAutoGame = gtk_check_button_new_with_label(_("Start new games immediately"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoGame, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoGame,
                                _("Whenever a game is complete, automatically "
                                  "start another one in the same match or session."));

    pow->pwAutoRoll = gtk_check_button_new_with_label(_("Roll the dice automatically"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoRoll, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoRoll,
                                _("On a human player's turn, if they are not "
                                  "permitted to double, then roll the dice immediately."));

    pow->pwAutoMove = gtk_check_button_new_with_label(_("Play forced moves automatically"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoMove, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoMove,
                                _("On a human player's turn, if there are no "
                                  "legal moves or only one legal move, then " "finish their turn for them."));

    pow->pwAutoBearoff = gtk_check_button_new_with_label(_("Play bearoff moves automatically"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoBearoff, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoBearoff,
                                _("On a human player's turn in a "
                                  "non-contact bearoff, if there is an "
                                  "unambiguous move which bears off as "
                                  "many checkers as possible, then " "choose that move automatically."));

    pow->pwAutoEndGame = gtk_check_button_new_with_label(_("End Game asks confirmation"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoEndGame, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoEndGame,
                                _("Ask confirmation when the End Game button from the toolbar is used."));

    pow->pwIllegal = gtk_check_button_new_with_label(_("Allow dragging to illegal points"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwIllegal), fGUIIllegal);
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwIllegal, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwIllegal,
                                _("If set, when considering your move "
                                  "you may temporarily move checkers onto "
                                  "points which cannot be reached with "
                                  "the current dice roll. If unset, you "
                                  "may move checkers only onto legal "
                                  "points.  Either way, the resulting "
                                  "move must be legal when you pick up " "the dice, or it will not be accepted."));

    pwf = gtk_frame_new(_("Variations"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pwf, FALSE, FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwf), 4);
#if GTK_CHECK_VERSION(3,0,0)
    pwb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwb = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwf), pwb);

    for (i = 0; i < NUM_VARIATIONS; ++i) {

        pow->apwVariations[i] =
            i ?
            gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON
                                                        (pow->apwVariations[0]),
                                                        gettext(aszVariations[i])) :
            gtk_radio_button_new_with_label(NULL, gettext(aszVariations[i]));

        gtk_box_pack_start(GTK_BOX(pwb), pow->apwVariations[i], FALSE, FALSE, 0);

        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->apwVariations[i]), bgvDefault == (bgvariation) i);

        gtk_widget_set_tooltip_text(pow->apwVariations[i], gettext(aszVariationsTooltips[i]));

    }

    /* disable entries if hypergammon databases are not available */

    for (i = 0; i < 3; ++i)
        gtk_widget_set_sensitive(GTK_WIDGET(pow->apwVariations[i + VARIATION_HYPERGAMMON_1]), apbcHyper[i] != NULL);
}

static void
append_cube_options(optionswidget * pow)
{
    GtkWidget *pwvbox;
    GtkWidget *pwev;
    GtkWidget *pwhbox;
#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwp;
#endif

    /* Cube options */

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvbox, gtk_label_new(_("Cube")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Cube")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    pow->pwCubeUsecube = gtk_check_button_new_with_label(_("Use doubling cube"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwCubeUsecube, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwCubeUsecube,
                                _("When the doubling cube is used, under certain "
                                  "conditions players may offer to raise the stakes "
                                  "of the game by using the \"double\" command."));
    g_signal_connect(G_OBJECT(pow->pwCubeUsecube), "toggled", G_CALLBACK(UseCubeToggled), pow);

    pow->pwAutoCrawford = gtk_check_button_new_with_label(_("Use Crawford rule"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoCrawford, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoCrawford,
                                _("In match play, the Crawford rule specifies that "
                                  "if either player reaches match point (i.e. is "
                                  "one point away from winning the match), then "
                                  "the doubling cube may not be used for the next " "game only."));

    pow->pwCubeJacoby = gtk_check_button_new_with_label(_("Use Jacoby rule"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwCubeJacoby, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwCubeJacoby,
                                _("Under the Jacoby rule, players may not score "
                                  "double or triple for a gammon or backgammon "
                                  "unless the cube has been doubled and accepted.  "
                                  "The Jacoby rule is only ever used in money " "games, not matches."));

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    pow->pwBeaversLabel = gtk_label_new(_("Maximum number of beavers:"));
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwBeaversLabel, FALSE, FALSE, 0);

    pow->padjCubeBeaver = GTK_ADJUSTMENT(gtk_adjustment_new(1, 0, 12, 1, 1, 0));
    pow->pwBeavers = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjCubeBeaver), 1, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwBeavers, TRUE, TRUE, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pow->pwBeavers), TRUE);
    gtk_widget_set_tooltip_text(pwev,
                                _("When doubled, a player may \"beaver\" (instantly "
                                  "redouble).  This option allows you to specify "
                                  "how many consecutive redoubles are permitted.  "
                                  "Beavers are only ever used in money games, not " "matches."));

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    pow->pwAutomaticLabel = gtk_label_new(_("Maximum automatic doubles:"));
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwAutomaticLabel, FALSE, FALSE, 0);

    pow->padjCubeAutomatic = GTK_ADJUSTMENT(gtk_adjustment_new(0, 0, 12, 1, 1, 0));
    pow->pwAutomatic = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjCubeAutomatic), 1, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwAutomatic, TRUE, TRUE, 0);
    gtk_widget_set_tooltip_text(pwev,
                                _("If the opening roll is a double, the players "
                                  "may choose to increase the cube value and "
                                  "reroll (an \"automatic double\").  This option "
                                  "allows you to control how many automatic doubles "
                                  "may be applied.  Automatic doubles are only "
                                  "ever used in money games, not matches."));
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pow->pwAutomatic), TRUE);
}

static void
append_tutor_options(optionswidget * pow)
{
    GtkWidget *pwvbox;
    GtkWidget *pwf;
    GtkWidget *pwev;
    GtkWidget *pwhbox;
#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwp;
#endif
    char **ppch;

    /* Tutor options */

    pwf = gtk_frame_new(NULL);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwf, GTK_ALIGN_START);
    gtk_widget_set_valign(pwf, GTK_ALIGN_START);
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwf), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwf, gtk_label_new(_("Tutor")));
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 6);
    gtk_container_add(GTK_CONTAINER(pwf), pwvbox);
#else
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Tutor")));
    gtk_container_add(GTK_CONTAINER(pwp), pwf);
    pwvbox = gtk_vbox_new(FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 6);
    gtk_container_add(GTK_CONTAINER(pwf), pwvbox);
#endif

    pow->pwTutor = gtk_check_button_new_with_label(_("Tutor mode"));
    gtk_frame_set_label_widget(GTK_FRAME(pwf), pow->pwTutor);
    gtk_widget_set_tooltip_text(pow->pwTutor,
                                _("When using the tutor, SHARK will "
                                  "analyse your decisions during play and prompt "
                                  "you if it thinks you are making a mistake."));

    g_signal_connect(G_OBJECT(pow->pwTutor), "toggled", G_CALLBACK(TutorToggled), pow);

    pow->pwTutorCube = gtk_check_button_new_with_label(_("Cube Decisions"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwTutorCube, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwTutorCube, _("Use the tutor for cube decisions."));

    pow->pwTutorChequer = gtk_check_button_new_with_label(_("Checker play"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwTutorChequer, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwTutorChequer, _("Use the tutor for checker play decisions."));

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 4);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Warning level:")), FALSE, FALSE, 0);
    pow->pwTutorSkill = gtk_combo_box_text_new();
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwTutorSkill, FALSE, FALSE, 0);
    for (ppch = aszTutor; *ppch; ppch++) {
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pow->pwTutorSkill), gettext(*ppch));
    }
    g_assert(nTutorSkillCurrent >= 0 && nTutorSkillCurrent <= 2);
    gtk_widget_set_tooltip_text(pwev,
                                _("Specify how bad SHARK must think a "
                                  "decision is before questioning you about a " "possible mistake."));

    gtk_widget_set_sensitive(pow->pwTutorSkill, fTutor);
    gtk_widget_set_sensitive(pow->pwTutorCube, fTutor);
    gtk_widget_set_sensitive(pow->pwTutorChequer, fTutor);
}

static void
append_display_options(optionswidget * pow)
{
    GtkWidget *pwvbox;
    GtkWidget *pwev;
    GtkWidget *pwhbox;
    GtkWidget *pw;
    GtkWidget *pwh;
    GtkWidget *pwEdit;
    GtkWidget *pwAnimBox;
    GtkWidget *pwFrame;
    GtkWidget *pwBox;
    GtkWidget *pwSpeed;
    GtkWidget *pwScale;
#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwp;
#endif

    BoardData *bd = BOARD(pwBoard)->board_data;

    /* Display options */

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvbox, gtk_label_new(_("Display")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Display")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    pow->pwGameClockwise = gtk_check_button_new_with_label(_("Clockwise movement"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwGameClockwise, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwGameClockwise,
                                _("Orient up the board so that player 1's checkers "
                                  "advance clockwise (and player 0 moves "
                                  "anticlockwise).  Otherwise, player 1 moves "
                                  "anticlockwise and player 0 moves clockwise."));

#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh = gtk_hbox_new(FALSE, 8);
#endif

    gtk_box_pack_start(GTK_BOX(pwvbox), pwh, FALSE, FALSE, 0);

    // pow->pwKeyName = gtk_check_button_new_with_label(_("Use SmartSit to sit at bottom of board in opened matches"));
    // gtk_box_pack_start(GTK_BOX(pwh), pow->pwKeyName, FALSE, FALSE, 0);
    // gtk_widget_set_tooltip_text(pow->pwKeyName,
    //                             _("(1) If you select a player to be player1 (the second player) "
    //                               "and sit at the bottom of the board, the player's name is "
    //                               "automatically added to the list of key player names. "
    //                               "(2) Then, when you open a new match, if such a key player is player0 "
    //                               "and player1 is unknown, they swap places."));

    pwEdit = gtk_button_new_with_label(_("Edit"));
    g_signal_connect(G_OBJECT(pwEdit), "clicked", G_CALLBACK(GTKCommandEditKeyNames), pow);	//(void *) pAnalDetails);
    gtk_box_pack_start(GTK_BOX(pwh), pwEdit, FALSE, FALSE, 0);
    AddText(pwh, _("Use SmartSit to automatically sit at bottom of board"));
    gtk_widget_set_tooltip_text(pwh,
                                _("SmartSit assumes that you'd like to arrange the board so "
                                  "you can sit at the bottom (i.e. so you can be player1, the "
                                  "second player). "
                                  "\n(1) LEARNING: If you select a player to be player1 "
                                  "and sit at the bottom of the board, SmartSit guesses that "
                                  "the player's name is one of your aliases, and adds it"
                                  "to a list of key player names (which you can edit here).  "
                                  "\n(2) APPLYING: When you open a new match from a file "
                                  "(e.g., from a game played on the internet), if "
                                  "player0 is a known key player name while player1 is unknown, "
                                  "they swap places automatically, so you can sit at the bottom "
                                  "of the board."));

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Move delay:")), FALSE, FALSE, 0);
    pow->padjDelay = GTK_ADJUSTMENT(gtk_adjustment_new(nDelay, 0, 3000, 1, 10, 0));
    pw = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjDelay), 1, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), pw, TRUE, TRUE, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pw), TRUE);
    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("ms")), FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pwev,
                                _("Set a delay so that SHARK "
                                  "will pause between each move, to give you a " "chance to see it."));

    pow->pwUseDiceIcon = gtk_check_button_new_with_label(_("Show dice below board when human player on roll"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwUseDiceIcon), bd->rd->fDiceArea);
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwUseDiceIcon, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwUseDiceIcon,
                                _("When it is your turn to roll, a pair of dice "
                                  "will be shown below the board, and you can "
                                  "click on them to roll.  Even if you choose not "
                                  "to show the dice, you can always roll by "
                                  "clicking the area in the middle of the board " "where the dice will land."));

    pow->pwShowIDs = gtk_check_button_new_with_label(_("Show Position ID in status bar"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwShowIDs), fShowIDs);
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwShowIDs, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwShowIDs,
                                _("One entry field will be shown above the board, "
                                  "which can be useful for recording, entering and "
                                  "exchanging board positions and match situations."));

#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
#else
    pwhbox = gtk_hbox_new(FALSE, 2);
#endif
    pow->pwShowPips = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pow->pwShowPips), _("None"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pow->pwShowPips), _("Pips"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pow->pwShowPips), _("EPC"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(pow->pwShowPips), MIN((int) gui_show_pips, (int) GUI_SHOW_PIPS_EPC));
    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Show Pips")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwShowPips, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwhbox, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwAnimBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwAnimBox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwvbox), pwAnimBox, FALSE, FALSE, 0);

    pwFrame = gtk_frame_new(_("Animation"));
    gtk_box_pack_start(GTK_BOX(pwAnimBox), pwFrame, FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,0,0)
    pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwBox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), pwBox);

    pow->pwAnimateNone = gtk_radio_button_new_with_label(NULL, _("None"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAnimateNone), animGUI == ANIMATE_NONE);
    gtk_box_pack_start(GTK_BOX(pwBox), pow->pwAnimateNone, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAnimateNone,
                                _("Do not display any kind of animation for " "automatically moved checkers."));

    pow->pwAnimateBlink =
        gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pow->pwAnimateNone), _("Blink moving checkers"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAnimateBlink), animGUI == ANIMATE_BLINK);
    gtk_box_pack_start(GTK_BOX(pwBox), pow->pwAnimateBlink, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAnimateBlink,
                                _("When automatically moving checkers, flash "
                                  "them between the original and final points."));

    pow->pwAnimateSlide =
        gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pow->pwAnimateNone), _("Slide moving checkers"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAnimateSlide), animGUI == ANIMATE_SLIDE);
    gtk_box_pack_start(GTK_BOX(pwBox), pow->pwAnimateSlide, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAnimateSlide,
                                _("Show automatically moved checkers moving across " "the board between the points."));

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwAnimBox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwSpeed = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwSpeed = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwSpeed);

    pow->padjSpeed = GTK_ADJUSTMENT(gtk_adjustment_new(nGUIAnimSpeed, 0, 7, 1, 1, 0));
#if GTK_CHECK_VERSION(3,0,0)
    pwScale = gtk_scale_new(GTK_ORIENTATION_HORIZONTAL, pow->padjSpeed);
#else
    pwScale = gtk_hscale_new(pow->padjSpeed);
#endif
    gtk_widget_set_size_request(pwScale, 100, -1);
    gtk_scale_set_draw_value(GTK_SCALE(pwScale), FALSE);
    gtk_scale_set_digits(GTK_SCALE(pwScale), 0);

    gtk_box_pack_start(GTK_BOX(pwSpeed), gtk_label_new(_("Speed:")), FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(pwSpeed), gtk_label_new(_("Slow")), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(pwSpeed), pwScale, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pwSpeed), gtk_label_new(_("Fast")), FALSE, FALSE, 4);
    gtk_widget_set_tooltip_text(pwev, _("Control the rate at which blinking or sliding " "checkers are displayed."));

    g_signal_connect(G_OBJECT(pow->pwAnimateNone), "toggled", G_CALLBACK(ToggleAnimation), pwSpeed);
    ToggleAnimation(pow->pwAnimateNone, pwSpeed);

    pow->pwGrayEdit = gtk_check_button_new_with_label(_("Gray board in edit mode"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwGrayEdit), fGUIGrayEdit);
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwGrayEdit, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwGrayEdit, _("Gray board in edit mode to make it clearer"));

    pow->pwDragTargetHelp = gtk_check_button_new_with_label(_("Show target help while dragging a checker"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwDragTargetHelp), fGUIDragTargetHelp);
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwDragTargetHelp, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwDragTargetHelp,
                                _("The possible target points for a move will be "
                                  "indicated by coloured rectangles when a checker "
                                  "has been dragged a short distance."));

    pow->pwDisplay = gtk_check_button_new_with_label(_("Display computer moves"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwDisplay, FALSE, FALSE, 0);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwDisplay), fDisplay);
    gtk_widget_set_tooltip_text(pow->pwDisplay,
                                _("Show each move made by a computer player.  You "
                                  "might want to turn this off when playing games "
                                  "between computer players, to speed things up."));

    pow->pwSetWindowPos = gtk_check_button_new_with_label(_("Restore window positions"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwSetWindowPos, FALSE, FALSE, 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwSetWindowPos), fGUISetWindowPos);
    gtk_widget_set_tooltip_text(pow->pwSetWindowPos,
                                _("Restore the previous size and position when "
                                  "recreating windows.  This is really the job "
                                  "of the session manager and window manager, "
                                  "but since some platforms have poor or missing "
                                  "window managers, SHARK tries to " "do the best it can."));

    pow->pwOutputMWC = gtk_check_button_new_with_label(_("Match equity as MWC"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwOutputMWC, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwOutputMWC,
                                _("Show match equities as match winning chances.  "
                                  "Otherwise, match equities will be shown as "
                                  "EMG (equivalent equity in a money game) " "points-per-game."));

    pow->pwOutputGWC = gtk_check_button_new_with_label(_("GWC as percentage"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwOutputGWC, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwOutputGWC,
                                _("Show game winning chances as percentages (e.g. "
                                  "58.3%).  Otherwise, game winning chances will "
                                  "be shown as probabilities (e.g. 0.583)."));

    pow->pwOutputMWCpst = gtk_check_button_new_with_label(_("MWC as percentage"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwOutputMWCpst, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwOutputMWCpst,
                                _("Show match winning chances as percentages (e.g. "
                                  "71.2%).  Otherwise, match winning chances will "
                                  "be shown as probabilities (e.g. 0.712)."));

    /* number of digits in output */

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    pw = gtk_label_new(_("Number of digits in output:"));
    gtk_box_pack_start(GTK_BOX(pwhbox), pw, FALSE, FALSE, 0);

    pow->padjDigits = GTK_ADJUSTMENT(gtk_adjustment_new(1, 0, MAX_OUTPUT_DIGITS, 1, 1, 0));
    pow->pwDigits = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjDigits), 1, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwDigits, TRUE, TRUE, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pow->pwDigits), TRUE);
    gtk_widget_set_tooltip_text(pwev,
                                _("Control the number of digits to be "
                                  "shown after the decimal point in "
                                  "probabilities and equities. "
                                  "This value is used throughout SHARK, "
                                  "i.e., in exported files, hints, analysis etc."
                                  "The default value of 3 results "
                                  "in equities output as +0.123. "
                                  "The equities and probabilities are internally "
                                  "stored with 7-8 digits, so it's possible to "
                                  "change the value "
                                  "after an analysis if you want more digits "
                                  "shown in the output. The output of match "
                                  "winning chances are derived from this value "
                                  "to produce numbers with approximately the same "
                                  "number of digits. The default value of 3 results "
                                  "in MWCs being output as 50.33%."));
}

static void
append_match_options(optionswidget * pow)
{
    GtkWidget *pwvbox;
    GtkWidget *pwev;
    GtkWidget *pwhbox;
    GtkWidget *pw;
    GtkWidget *pwf;
    GtkWidget *pwb;
    GtkWidget *pwhoriz;
    GtkWidget *pwLabelFile;
#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwp;
#endif

    /* Match options */

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvbox, gtk_label_new(_("Match")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Match")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Default match length:")), FALSE, FALSE, 0);

    pow->padjLength = GTK_ADJUSTMENT(gtk_adjustment_new(nDefaultLength, 0, 99, 1, 1, 0));
    pw = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjLength), 1, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), pw, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(Q_("length|points")), FALSE, FALSE, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pw), TRUE);
    gtk_widget_set_tooltip_text(pwev, _("Specify the default length to use when starting " "new matches."));

    pwf = gtk_frame_new(_("Match equity table"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pwf, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwf), 4);
#if GTK_CHECK_VERSION(3,0,0)
    pwb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwb = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwf), pwb);

#if GTK_CHECK_VERSION(3,0,0)
    pwhoriz = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhoriz = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwb), pwhoriz);
    gtk_box_pack_start(GTK_BOX(pwhoriz), gtk_label_new(_("Current:")), FALSE, FALSE, 2);
    pwLabelFile = gtk_label_new((char *) miCurrent.szFileName);
    gtk_box_pack_end(GTK_BOX(pwhoriz), pwLabelFile, FALSE, FALSE, 2);
    pow->pwLoadMET = gtk_button_new_with_label(_("Load..."));
    gtk_box_pack_start(GTK_BOX(pwb), pow->pwLoadMET, FALSE, FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pow->pwLoadMET), 2);
    gtk_widget_set_tooltip_text(pow->pwLoadMET, _("Read a file containing a match equity table."));

    g_signal_connect(G_OBJECT(pow->pwLoadMET), "clicked", G_CALLBACK(SetMET), (gpointer) pwLabelFile);

    pow->pwCubeInvert = gtk_check_button_new_with_label(_("Invert table"));
    gtk_box_pack_start(GTK_BOX(pwb), pow->pwCubeInvert, FALSE, FALSE, 0);

    /* similar tooltip is used in gtkmet.c:GTKShowMatchEquityTable() */
    gtk_widget_set_tooltip_text(pow->pwCubeInvert,
                                _("For non-symmetric tables, "
                                  "use the specified match equity table "
                                  "around the other way (i.e., swap the players before "
                                  "looking up equities in the table)."));

    gtk_widget_set_sensitive(pow->pwLoadMET, fCubeUse);
    gtk_widget_set_sensitive(pow->pwCubeInvert, fCubeUse);
}

static void
append_sound_options(optionswidget * pow)
{
    GtkWidget *pwvboxMain;
    GtkWidget *pwhboxTop;
    GtkWidget *pwvboxTop;
    GtkWidget *pwScrolled;
    GtkWidget *pwhbox;
    GtkWidget *pwvboxDetails;
    GtkWidget *pwLabel;
    gnubgsound i;
    GtkTreeIter iter;
    GtkCellRenderer *renderer = gtk_cell_renderer_text_new();
    GtkListStore *store = gtk_list_store_new(1, G_TYPE_STRING);

#if GTK_CHECK_VERSION(3,0,0)
    pwvboxMain = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvboxMain = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwvboxMain), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvboxMain, gtk_label_new(_("Sound")));
#if GTK_CHECK_VERSION(3,0,0)
    pwhboxTop = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwhboxTop = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwvboxMain), pwhboxTop, TRUE, TRUE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwvboxTop = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvboxTop = gtk_vbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwhboxTop), pwvboxTop, TRUE, TRUE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwhbox = gtk_hbox_new(FALSE, 0);
#endif
    pwLabel = gtk_label_new(_("Sound command:"));
    gtk_box_pack_start(GTK_BOX(pwhbox), pwLabel, FALSE, FALSE, 0);
    pwSoundCommand = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(pwSoundCommand), sound_get_command());
    gtk_box_pack_start(GTK_BOX(pwhbox), pwSoundCommand, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(pwvboxTop), pwhbox, FALSE, FALSE, 0);

    soundBeepIllegal = gtk_check_button_new_with_label(_("Beep on invalid input"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(soundBeepIllegal), fGUIBeep);
    gtk_box_pack_start(GTK_BOX(pwvboxTop), soundBeepIllegal, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(soundBeepIllegal, _("Emit a warning beep if invalid moves are attempted."));

    soundsEnabled = gtk_check_button_new_with_label(_("Enable sound effects"));
    gtk_box_pack_start(GTK_BOX(pwvboxTop), soundsEnabled, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(soundsEnabled,
                                _("Have SHARK make " "sound effects when various events occur."));
    g_signal_connect(G_OBJECT(soundsEnabled), "toggled", G_CALLBACK(SoundToggled), NULL);
#define SOUND_COL 0
    for (i = (gnubgsound) 0; i < NUM_SOUNDS; i++) {
        /* Copy sound path data to be used in dialog */
        soundDetails[i].Path = GetSoundFile(i);

        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, SOUND_COL, Q_(sound_description[i]), -1);
    }

    soundList = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(G_OBJECT(store));    /* The view now holds a reference.  We can get rid
                                         * of our own reference */
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(soundList)), GTK_SELECTION_BROWSE);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(soundList), -1, _("Sound Event"),
                                                renderer, "text", SOUND_COL, NULL);
    gtk_tree_view_set_headers_clickable(GTK_TREE_VIEW(soundList), FALSE);
    g_signal_connect(soundList, "cursor-changed", G_CALLBACK(SoundSelected), NULL);
    g_signal_connect(soundList, "map_event", G_CALLBACK(SoundGrabFocus), NULL);
    g_signal_connect(soundList, "destroy", G_CALLBACK(SoundTidy), NULL);

    pwScrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwScrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(pwScrolled), soundList);

    gtk_box_pack_start(GTK_BOX(pwvboxTop), pwScrolled, TRUE, TRUE, 0);

    soundFrame = gtk_frame_new(NULL);
    gtk_box_pack_start(GTK_BOX(pwvboxMain), soundFrame, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwvboxDetails = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
#else
    pwvboxDetails = gtk_vbox_new(FALSE, 4);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwvboxDetails), 4);
    soundEnabled = gtk_check_button_new_with_label(_("Enabled"));
    g_signal_connect(soundEnabled, "clicked", G_CALLBACK(SoundEnabledClicked), NULL);
    gtk_box_pack_start(GTK_BOX(pwvboxDetails), soundEnabled, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwhbox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Path:")), FALSE, FALSE, 0);
    soundPath = gtk_entry_new();
    g_signal_connect(soundPath, "changed", G_CALLBACK(PathChanged), NULL);
    gtk_box_pack_start(GTK_BOX(pwhbox), soundPath, TRUE, TRUE, 0);
    soundPathButton = gtk_button_new_with_label(_("Browse"));
    g_signal_connect(soundPathButton, "clicked", G_CALLBACK(SoundChangePathClicked), NULL);
    gtk_box_pack_start(GTK_BOX(pwhbox), soundPathButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pwvboxDetails), pwhbox, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    soundPlayButton = gtk_button_new_with_label(_("Play Sound"));
    g_signal_connect(soundPlayButton, "clicked", G_CALLBACK(SoundPlayClicked), NULL);
    gtk_box_pack_start(GTK_BOX(pwhbox), soundPlayButton, FALSE, FALSE, 0);
    /* sound default button */
    soundDefaultButton = gtk_button_new_with_label(_("Reset Default"));
    g_signal_connect(soundDefaultButton, "clicked", G_CALLBACK(SoundDefaultClicked), NULL);
    gtk_box_pack_start(GTK_BOX(pwhbox), soundDefaultButton, FALSE, FALSE, 0);

    /* sound all defaults button */
    soundAllDefaultButton = gtk_button_new_with_label(_("Reset All to Defaults"));
    g_signal_connect(soundAllDefaultButton, "clicked", G_CALLBACK(SoundAllDefaultClicked), NULL);
    gtk_box_pack_start(GTK_BOX(pwhbox), soundAllDefaultButton, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(pwvboxDetails), pwhbox, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(soundFrame), pwvboxDetails);

    /* Set true so event fired */
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(soundsEnabled), TRUE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(soundsEnabled), fSound);
}

static void
append_dice_options(optionswidget * pow)
{
    GtkWidget *pwvbox, *pwhbox, *pwvbox2, *pwvbox3, *pw, *frame;
#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwp;
#endif
    unsigned int i;
    unsigned long nRandom;
#if defined(HAVE_LIBGMP)
    int blumblum = TRUE;
#else
    int blumblum = FALSE;
#endif
    int rngsAdded = 0, rngSelected = -1;

    free(InitRNG(&nRandom, NULL, FALSE, rngCurrent));

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvbox, gtk_label_new(_("Dice")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Dice")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    frame = gtk_frame_new(_("Dice generation"));
    gtk_box_pack_start(GTK_BOX(pwvbox), frame, TRUE, TRUE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwvbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
#else
    pwvbox2 = gtk_vbox_new(FALSE, 1);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox2), 4);
    gtk_container_add(GTK_CONTAINER(frame), pwvbox2);

    pow->pwRngComboBox = NULL;

    for (i = 0; i < NUM_RNGS; i++) {
        if (i >= NUM_RNGS - 3) {
            pow->apwDice[i] =
                gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pow->apwDice[0]), gettext(aszRNG[i]));
            gtk_box_pack_start(GTK_BOX(pwvbox2), pow->apwDice[i], FALSE, FALSE, 0);
            gtk_widget_set_tooltip_text(pow->apwDice[i], gettext(aszRNGTip[i]));
            g_signal_connect(G_OBJECT(pow->apwDice[i]), "toggled", G_CALLBACK(DiceToggled), pow);
        }
        if (i < NUM_RNGS - 3) {
            if (i == 0) {
                pow->apwDice[0] = gtk_radio_button_new_with_label(NULL, _("Random number generator"));
                gtk_box_pack_start(GTK_BOX(pwvbox2), pow->apwDice[0], FALSE, FALSE, 0);
                g_signal_connect(G_OBJECT(pow->apwDice[0]), "toggled", G_CALLBACK(DiceToggled), pow);

#if GTK_CHECK_VERSION(3,0,0)
                pwvbox3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
                pwvbox3 = gtk_vbox_new(FALSE, 0);
#endif
                gtk_box_pack_start(GTK_BOX(pwvbox2), pwvbox3, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
                pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
                pwhbox = gtk_hbox_new(FALSE, 0);
#endif
                gtk_box_pack_start(GTK_BOX(pwvbox3), pwhbox, FALSE, FALSE, 0);

                /* RNG types */
                pow->pwRngComboBox = gtk_combo_box_text_new();
                gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwRngComboBox, FALSE, FALSE, 26);
                /* NB. Doesn't look like gtk currently supports tooltips for individual combobox entries */
                gtk_widget_set_tooltip_text(pow->pwRngComboBox, _("Select a random number generator to use"));

                /* Seed */
#if GTK_CHECK_VERSION(3,0,0)
                pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
                pwhbox = gtk_hbox_new(FALSE, 0);
#endif
                gtk_box_pack_start(GTK_BOX(pwvbox3), pwhbox, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
                pow->pwSeed = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
                pow->pwSeed = gtk_hbox_new(FALSE, 0);
#endif
                gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwSeed, TRUE, TRUE, 26);
                gtk_box_pack_start(GTK_BOX(pow->pwSeed), gtk_label_new(_("Seed: ")), FALSE, FALSE, 0);

#if defined(HAVE_LIBGMP)
                /* 9007199254740992 is 2^53, the largest integer
                 * that can be represented exactly in a gdouble */
                pow->padjSeed = GTK_ADJUSTMENT(gtk_adjustment_new((gdouble) 0, 0, 9007199254740992, 1, 1, 0));
#else
                pow->padjSeed = GTK_ADJUSTMENT(gtk_adjustment_new((gdouble) 0, 0, UINT_MAX, 1, 1, 0));
#endif

                pw = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjSeed), 1, 0);
                gtk_box_pack_start(GTK_BOX(pow->pwSeed), pw, FALSE, FALSE, 0);
                gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pw), TRUE);

                gtk_widget_set_tooltip_text(pow->pwSeed,
                                            _("The seed is a number used to initialise the dice rolls generator. Reusing the same seed allows to reproduce the dice sequence. 0 is a special value that leaves SHARK use a random value."));

                pow->fChanged = 0;
                g_signal_connect(G_OBJECT(pw), "changed", G_CALLBACK(SeedChanged), &pow->fChanged);

            }

            if (!(i == RNG_BBS && !blumblum)) {
                gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pow->pwRngComboBox), gettext(aszRNG[i]));
                if (i == rngCurrent)
                    rngSelected = rngsAdded;
                rngsAdded++;
            }
        }
    }

    if (rngSelected == -1)
        rngSelected = rngsAdded - 1;
    gtk_combo_box_set_active(GTK_COMBO_BOX(pow->pwRngComboBox), rngSelected);

    /* dice manipulation */

    /* Enable dice manipulation-widget */

    pow->pwCheat =
        gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON
                                                    (pow->apwDice[NUM_RNGS - 1]), _("Dice manipulation"));

    gtk_box_pack_start(GTK_BOX(pwvbox2), pow->pwCheat, FALSE, FALSE, 0);

    /* select rolls for player */

#if GTK_CHECK_VERSION(3,0,0)
    pow->pwCheatRollBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pow->pwCheatRollBox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_box_pack_start(GTK_BOX(pwvbox2), pow->pwCheatRollBox, FALSE, FALSE, 0);

    for (i = 0; i < 2; ++i) {
        static const char *aszCheatRoll[] = {
            N_("best"), N_("second best"), N_("third best"),
            N_("4th best"), N_("5th best"), N_("6th best"),
            N_("7th best"), N_("8th best"), N_("9th best"),
            N_("10th best"),
            N_("median"),
            N_("10th worst"),
            N_("9th worst"), N_("8th worst"), N_("7th worst"),
            N_("6th worst"), N_("5th worst"), N_("4th worst"),
            N_("third worst"), N_("second worst"), N_("worst"),
            NULL
        };
        char *sz;
        const char **ppch;

#if GTK_CHECK_VERSION(3,0,0)
        pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
        pwhbox = gtk_hbox_new(FALSE, 4);
#endif
        gtk_box_pack_start(GTK_BOX(pow->pwCheatRollBox), pwhbox, TRUE, TRUE, 0);

        gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Always roll the ")), FALSE, FALSE, 0);

        pow->apwCheatRoll[i] = gtk_combo_box_text_new();
        gtk_box_pack_start(GTK_BOX(pwhbox), pow->apwCheatRoll[i], FALSE, FALSE, 0);
        gtk_container_set_border_width(GTK_CONTAINER(pow->apwCheatRoll[i]), 1);
        /* the 21 choices drop down below the box in three columns (a single long list opened with a large empty
         * space above its first entry) */
        gtk_combo_box_set_wrap_width(GTK_COMBO_BOX(pow->apwCheatRoll[i]), 3);

        for (ppch = aszCheatRoll; *ppch; ++ppch)
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pow->apwCheatRoll[i]), gettext(*ppch));

        sz = g_strdup_printf(_("roll for player %s."), ap[i].szName);

        gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(sz), FALSE, FALSE, 0);

        g_free(sz);

    }
    gtk_widget_set_tooltip_text(pow->pwCheat,
                                _("Now it's proven! SHARK is able to "
                                  "manipulate the dice. This is meant as a "
                                  "learning tool. Examples of use: (a) learn "
                                  "how to double aggressively after a good opening "
                                  "sequence, (b) learn to control your temper "
                                  "while things are going bad, (c) learn to play "
                                  "very good or very bad rolls, or (d) just have fun."));

    /* Shark Bite special dice (same radio group as the other dice sources) */
    pow->pwSharkBite = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pow->pwCheat), _("Shark Bite"));
    gtk_box_pack_start(GTK_BOX(pwvbox2), pow->pwSharkBite, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwSharkBite,
                                _("Special dice: after a player makes a mistake in a checker play, "
                                  "the next roll of the opponent is drawn from the best rolls for the opponent. "
                                  "The bigger the mistake, the better the pool of rolls. "
                                  "Uses the ISAAC generator. Settings are in shark_bite.ini."));

    /* Re-roll dice mode (same radio group) */
    pow->pwReroll = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pow->pwCheat), _("Re-roll"));
    gtk_box_pack_start(GTK_BOX(pwvbox2), pow->pwReroll, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwReroll,
                                _("After rolling, you may throw the dice away and roll again, "
                                  "3 times per player in each game. The new roll is final. "
                                  "Uses the ISAAC generator."));

    pow->pwHigherDieFirst = gtk_check_button_new_with_label(_("Show higher die on left"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwHigherDieFirst), fGUIHighDieFirst);
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwHigherDieFirst, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwHigherDieFirst,
                                _("Force the higher of the two dice to be shown " "on the left."));

    /* get the sensitivity of the widgets right */
    DiceToggled(NULL, pow);

    /* the dice type can not be changed during a match (grey out the whole dice group, with a quiet note) */
    if (!(fX && GTKInReviewMode()) && DiceTypeLocked()) {
        GtkWidget *pwNote = gtk_label_new(_("The dice type can not be changed during a match."));

        for (i = 0; i < NUM_RNGS; i++)
            if (pow->apwDice[i])
                gtk_widget_set_sensitive(pow->apwDice[i], FALSE);
        gtk_widget_set_sensitive(pow->pwCheat, FALSE);
        gtk_widget_set_sensitive(pow->pwSharkBite, FALSE);
        gtk_widget_set_sensitive(pow->pwReroll, FALSE);
        gtk_widget_set_sensitive(pow->pwCheatRollBox, FALSE);
        if (pow->pwRngComboBox)
            gtk_widget_set_sensitive(pow->pwRngComboBox, FALSE);
        gtk_widget_set_halign(pwNote, GTK_ALIGN_START);
        gtk_box_pack_start(GTK_BOX(pwvbox2), pwNote, FALSE, FALSE, 0);
        gtk_widget_show(pwNote);
    }
}

static void
append_other_options(optionswidget * pow)
{
    GtkWidget *pwvbox, *pwvbox2;
    GtkWidget *pwf;
    GtkWidget *pwev;
    GtkWidget *pwhbox;
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *grid;
#else
    GtkWidget *table;
    GtkWidget *pwp;
#endif
    GtkWidget *label;
    GtkWidget *pw;
    GtkWidget *pwScale;

    /* Other options */

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwvbox, gtk_label_new(_("Other")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Other")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    pow->pwConfStart = gtk_check_button_new_with_label(_("Confirm when aborting game"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwConfStart, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwConfStart,
                                _("Ask for confirmation when ending a game or "
                                  "starting a new game would erase the record " "of the game in progress."));

    pow->pwConfOverwrite = gtk_check_button_new_with_label(_("Confirm when overwriting existing files"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwConfOverwrite, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwConfOverwrite, _("Ask for confirmation when overwriting existing files."));

    pow->pwRecordGames = gtk_check_button_new_with_label(_("Record all games"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwRecordGames, FALSE, FALSE, 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwRecordGames), fRecord);
    gtk_widget_set_tooltip_text(pow->pwRecordGames,
                                _("Keep the game records for all previous games in "
                                  "the current match or session.  You might want "
                                  "to disable this when playing extremely long "
                                  "matches or sessions, to save memory."));

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    /* goto first game upon loading option */

    pow->pwGotoFirstGame = gtk_check_button_new_with_label(_("Goto first game when loading matches or sessions"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwGotoFirstGame, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwGotoFirstGame,
                                _("This option controls whether SHARK "
                                  "shows the board after the last move in the "
                                  "match, game, or session or whether it should "
                                  "show the first move in the first game"));

    /* display styles in game list */

    pow->pwGameListStyles = gtk_check_button_new_with_label(_("Display colours for marked moves in game list"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwGameListStyles, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwGameListStyles,
                                _("This option controls whether moves in the "
                                  "game list window are shown in different " "colours depending on their analysis"));

    /* focus on same player when moving to next marked move */

    pow->pwMarkedSamePlayer = gtk_check_button_new_with_label(_("Focus on same player when moving between marked moves"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwMarkedSamePlayer, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwMarkedSamePlayer,
                                _("This option enables jumps between moves in the "
                                  "game list window (using the red arrows) to stay within the same player, "
                                  "thus allowing a player to focus on his own mistakes only"));



#if GTK_CHECK_VERSION(3,0,0)
    grid = gtk_grid_new();
#else
    table = gtk_table_new(2, 3, FALSE);
#endif

    label = gtk_label_new(_("Default SGF folder:"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_grid_attach(GTK_GRID(grid), label, 0, 0, 1, 1);
#else
    gtk_misc_set_alignment(GTK_MISC(label), 0.0, 0.5);
    gtk_table_attach_defaults(GTK_TABLE(table), label, 0, 1, 0, 1);
#endif
    pow->pwDefaultSGFFolder = gtk_file_chooser_button_new(NULL, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
    if (default_sgf_folder)
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(pow->pwDefaultSGFFolder), default_sgf_folder);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_hexpand(pow->pwDefaultSGFFolder, TRUE);
    gtk_grid_attach(GTK_GRID(grid), pow->pwDefaultSGFFolder, 1, 0, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(table), pow->pwDefaultSGFFolder, 1, 2, 0, 1);
#endif

    label = gtk_label_new(_("Default Import folder:"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_grid_attach(GTK_GRID(grid), label, 0, 1, 1, 1);
#else
    gtk_misc_set_alignment(GTK_MISC(label), 0.0, 0.5);
    gtk_table_attach_defaults(GTK_TABLE(table), label, 0, 1, 1, 2);
#endif
    pow->pwDefaultImportFolder = gtk_file_chooser_button_new(NULL, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
    if (default_import_folder)
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(pow->pwDefaultImportFolder), default_import_folder);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(grid), pow->pwDefaultImportFolder, 1, 1, 1, 1);
    gtk_widget_set_hexpand(pow->pwDefaultImportFolder, TRUE);
#else
    gtk_table_attach_defaults(GTK_TABLE(table), pow->pwDefaultImportFolder, 1, 2, 1, 2);
#endif

    label = gtk_label_new(_("Default Export folder:"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_widget_set_valign(label, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(label, TRUE);
    gtk_grid_attach(GTK_GRID(grid), label, 0, 2, 1, 1);
#else
    gtk_misc_set_alignment(GTK_MISC(label), 0.0, 0.5);
    gtk_table_attach_defaults(GTK_TABLE(table), label, 0, 1, 2, 3);
#endif
    pow->pwDefaultExportFolder = gtk_file_chooser_button_new(NULL, GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
    if (default_export_folder)
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(pow->pwDefaultExportFolder), default_export_folder);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(grid), pow->pwDefaultExportFolder, 1, 2, 1, 1);
    gtk_widget_set_hexpand(pow->pwDefaultExportFolder, TRUE);
#else
    gtk_table_attach_defaults(GTK_TABLE(table), pow->pwDefaultExportFolder, 1, 2, 2, 3);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    gtk_box_pack_start(GTK_BOX(pwvbox), grid, FALSE, FALSE, 3);
#else
    gtk_box_pack_start(GTK_BOX(pwvbox), table, FALSE, FALSE, 3);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    label = gtk_label_new(_("Web browser:"));
    gtk_box_pack_start(GTK_BOX(pwhbox), label, FALSE, FALSE, 0);

    pow->pwWebBrowser = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(pow->pwWebBrowser), get_web_browser());
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwWebBrowser, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(pwvbox), pwhbox, FALSE, FALSE, 3);

    /* start of Performance frame */

    pwf = gtk_frame_new(_("Performance"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pwf, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvbox2 = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwf), pwvbox2);

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox2), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pw);

    pow->padjCache = GTK_ADJUSTMENT(gtk_adjustment_new(GetEvalCacheSize(), 0, CACHE_SIZE_GUIMAX - 16, 1, 1, 0));
#if GTK_CHECK_VERSION(3,0,0)
    pwScale = gtk_scale_new(GTK_ORIENTATION_HORIZONTAL, pow->padjCache);
#else
    pwScale = gtk_hscale_new(pow->padjCache);
#endif
    gtk_widget_set_size_request(pwScale, 100, -1);
    gtk_scale_set_draw_value(GTK_SCALE(pwScale), TRUE);
    g_signal_connect(G_OBJECT(pwScale), "format-value", G_CALLBACK(CacheSizeString), NULL);
    gtk_scale_set_digits(GTK_SCALE(pwScale), 0);

    gtk_box_pack_start(GTK_BOX(pw), gtk_label_new(_("Cache:")), FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(pw), gtk_label_new(_("Small")), FALSE, FALSE, 4);
    gtk_box_pack_start(GTK_BOX(pw), pwScale, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(pw), gtk_label_new(_("Large")), FALSE, FALSE, 4);
    gtk_widget_set_tooltip_text(pwev,
                                _("SHARK uses a cache of previous "
                                  "evaluations to speed up processing. "
                                  "Increasing the size will help evaluations "
                                  "complete more quickly, although its benefits "
                                  "decreases relatively fast.\n"
                                  "The default value is fine for "
                                  "2-ply play and analysis. Higher values "
                                  "will help a little for higher plies "
                                  "evaluations and for rollouts."));

#if defined(USE_MULTITHREAD)
    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_box_pack_start(GTK_BOX(pwvbox2), pwev, FALSE, FALSE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_add(GTK_CONTAINER(pwev), pwhbox);

    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Eval threads:")), FALSE, FALSE, 0);
    pow->padjThreads = GTK_ADJUSTMENT(gtk_adjustment_new(MT_GetNumThreads(), 1, MIN(MAX_NUMTHREADS, g_get_num_processors()), 1, 1, 0));
    pw = gtk_spin_button_new(GTK_ADJUSTMENT(pow->padjThreads), 1, 0);
    gtk_widget_set_size_request(GTK_WIDGET(pw), 50, -1);
    gtk_box_pack_start(GTK_BOX(pwhbox), pw, FALSE, FALSE, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pw), TRUE);
    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("threads")), FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pwev,
                                _("The number of threads to use in multi-threaded operations. "
                                  "This should be set to the number of logical processing units available or less."));
#endif

#if defined(HAVE_SETPRIORITY) || WIN32
    BuildRadioButtons(pwvbox2, pow->pwPriority,
        _("Set SHARK process priority:"),
        _("Select what priority to use for the SHARK process. "
        "For example, set a low priority so rollouts and analysis don't bother other applications."
        ),
        aszPriority, NUM_PRIORITY, DefaultPriority);
#endif

    /* end of Performance frame */

#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    pwhbox = gtk_hbox_new(FALSE, 4);
#endif
    gtk_box_pack_start(GTK_BOX(pwvbox), pwhbox, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("Auto save frequency")), FALSE, FALSE, 0);

    pow->pwAutoSaveTime = gtk_spin_button_new_with_range(1, 240, 1);
    gtk_box_pack_start(GTK_BOX(pwhbox), pow->pwAutoSaveTime, FALSE, FALSE, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pow->pwAutoSaveTime), TRUE);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pow->pwAutoSaveTime), nAutoSaveTime);
    gtk_widget_set_tooltip_text(pow->pwAutoSaveTime,
                                _("Set the auto save frequency. You must also enable backup during analysis and/or during rollout"));
    gtk_box_pack_start(GTK_BOX(pwhbox), gtk_label_new(_("minute(s)")), FALSE, FALSE, 0);

    pow->pwAutoSaveRollout = gtk_check_button_new_with_label(_("Auto save rollouts"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoSaveRollout, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoSaveRollout, _("Auto save during and after rollouts"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoSaveRollout), fAutoSaveRollout);

    pow->pwAutoSaveAnalysis = gtk_check_button_new_with_label(_("Auto save analysis"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoSaveAnalysis, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoSaveAnalysis, _("Auto save during and after analysis of games and matches"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoSaveAnalysis), fAutoSaveAnalysis);

    pow->pwAutoSaveConfirmDelete = gtk_check_button_new_with_label(_("Confirm deletion of auto saves"));
    gtk_box_pack_start(GTK_BOX(pwvbox), pow->pwAutoSaveConfirmDelete, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pow->pwAutoSaveConfirmDelete, _("Ask before auto saves are deleted"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoSaveConfirmDelete), fAutoSaveConfirmDelete);
}

static GtkWidget *
OptionsPages(optionswidget * pow)
{
    GtkWidget *pwp;

    pow->pwNoteBook = gtk_notebook_new();
    gtk_container_set_border_width(GTK_CONTAINER(pow->pwNoteBook), 8);

    append_game_options(pow);
    append_cube_options(pow);
    append_tutor_options(pow);
    append_display_options(pow);
    append_match_options(pow);
    append_sound_options(pow);
    append_dice_options(pow);

    /* Database options */
#if GTK_CHECK_VERSION(3,0,0)
    pwp = RelationalOptions();
#else
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_add(GTK_CONTAINER(pwp), RelationalOptions());
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    relPage = gtk_notebook_append_page(GTK_NOTEBOOK(pow->pwNoteBook), pwp, gtk_label_new(_("Database")));
    relPageActivated = FALSE;

    append_other_options(pow);

    return pow->pwNoteBook;
}

static char checkupdate_sz[128];
static int checkupdate_n;

#define CHECKUPDATE(button,flag,string) \
   checkupdate_n = gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( (button) ) ); \
   if ( checkupdate_n != (flag)){ \
           sprintf(checkupdate_sz, (string), checkupdate_n ? "on" : "off"); \
           UserCommand(checkupdate_sz); \
   }

static void
SetSoundSettings(void)
{
    gnubgsound i;
    outputoff();
    fGUIBeep = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(soundBeepIllegal));
    CHECKUPDATE(soundBeepIllegal, fGUIBeep, "set gui beep %s");
    CHECKUPDATE(soundsEnabled, fSound, "set sound enable %s");
    for (i = (gnubgsound) 0; i < NUM_SOUNDS; i++) {
        if (*soundDetails[i].Path)
            SetSoundFile(i, soundDetails[i].Path);
        else
            SetSoundFile(i, "");
    }
    sound_set_command(gtk_entry_get_text(GTK_ENTRY(pwSoundCommand)));
    outputon();
}

static void
OptionsOK(GtkWidget * pw, optionswidget * pow)
{
    char sz[128];
    int n, f;
    unsigned int u, i;
    gchar *filename, *command, *tmp, *newfolder;
    const gchar *new_browser;

    BoardData *bd = BOARD(pwBoard)->board_data;

    gtk_widget_hide(gtk_widget_get_toplevel(pw));

    CHECKUPDATE(pow->pwAutoBearoff, fAutoBearoff, "set automatic bearoff %s");
    CHECKUPDATE(pow->pwAutoCrawford, fAutoCrawford, "set automatic crawford %s");
    f = GetWarningEnabled(WARN_ENDGAME);
    CHECKUPDATE(pow->pwAutoEndGame, f, "set warning endgame %s");
    CHECKUPDATE(pow->pwAutoGame, fAutoGame, "set automatic game %s");
    CHECKUPDATE(pow->pwAutoRoll, fAutoRoll, "set automatic roll %s");
    CHECKUPDATE(pow->pwAutoMove, fAutoMove, "set automatic move %s");
    CHECKUPDATE(pow->pwTutor, fTutor, "set tutor mode %s");
    CHECKUPDATE(pow->pwTutorCube, fTutorCube, "set tutor cube %s");
    CHECKUPDATE(pow->pwTutorChequer, fTutorChequer, "set tutor chequer %s");
    {
        GtkTreeModel *model;
        GtkTreeIter iter;

        model = gtk_combo_box_get_model(GTK_COMBO_BOX(pow->pwTutorSkill));

        if (gtk_combo_box_get_active_iter(GTK_COMBO_BOX(pow->pwTutorSkill), &iter)) {
            gchar *selection;
            gtk_tree_model_get(model, &iter, 0, &selection, -1);

            if (!strcmp(selection, gettext(aszTutor[0]))) {     /* N_("Doubtful") */
                if (TutorSkill != SKILL_DOUBTFUL)
                    UserCommand("set tutor skill doubtful");
            } else if (!strcmp(selection, gettext(aszTutor[1]))) {      /* N_("Bad") */
                if (TutorSkill != SKILL_BAD)
                    UserCommand("set tutor skill bad");
            } else if (!strcmp(selection, gettext(aszTutor[2]))) {      /* N_("Very Bad") */
                if (TutorSkill != SKILL_VERYBAD)
                    UserCommand("set tutor skill very bad");
            } else {
                /* g_assert(FALSE); Unknown Selection, defaulting */
                if (TutorSkill != SKILL_DOUBTFUL)
                    UserCommand("set tutor skill doubtful");
            }
            g_free(selection);
        }
    }

    CHECKUPDATE(pow->pwCubeUsecube, fCubeUse, "set cube use %s");
    CHECKUPDATE(pow->pwCubeJacoby, fJacoby, "set jacoby %s");
    CHECKUPDATE(pow->pwCubeInvert, fInvertMET, "set invert met %s");

    CHECKUPDATE(pow->pwGameClockwise, fClockwise, "set clockwise %s");
    // CHECKUPDATE(pow->pwKeyName, fUseKeyNames, "set usekeynames %s");

    for (i = 0; i < NUM_VARIATIONS; ++i)
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->apwVariations[i])) && bgvDefault != (bgvariation) i) {
            sprintf(sz, "set variation %s", aszVariationCommands[i]);
            UserCommand(sz);
            break;
        }

    CHECKUPDATE(pow->pwOutputMWC, fOutputMWC, "set output mwc %s");
    CHECKUPDATE(pow->pwOutputGWC, fOutputWinPC, "set output winpc %s");
    CHECKUPDATE(pow->pwOutputMWCpst, fOutputMatchPC, "set output matchpc %s");

    if ((n = (int) gtk_adjustment_get_value(pow->padjDigits)) != fOutputDigits) {
        sprintf(sz, "set output digits %d", n);
        UserCommand(sz);
    }

    /* ... */

    CHECKUPDATE(pow->pwConfStart, fConfirmNew, "set confirm new %s");
    CHECKUPDATE(pow->pwConfOverwrite, fConfirmSave, "set confirm save %s");

    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjCubeAutomatic)) != cAutoDoubles) {
        sprintf(sz, "set automatic doubles %u", u);
        UserCommand(sz);
    }

    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjCubeBeaver)) != nBeavers) {
        sprintf(sz, "set beavers %u", u);
        UserCommand(sz);
    }

    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjLength)) != nDefaultLength) {
        sprintf(sz, "set matchlength %u", u);
        UserCommand(sz);
    }

    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->apwDice[0]))) {     /* rng selected */
        char *selRNG = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(pow->pwRngComboBox));
        for (i = 0; i < NUM_RNGS - 3; i++) {
            if (!strcmp(selRNG, gettext(aszRNG[i])))
                break;
        }
        g_free(selRNG);
    } else {
        for (i = NUM_RNGS - 3; i < NUM_RNGS; i++) {
            if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->apwDice[i])))
                break;
        }
    }
    if (i < RNG_FILE && i != (unsigned int) rngCurrent) {

        static const char *set_rng_cmds[NUM_RNGS] = {
            "set rng bbs",
            "set rng isaac",
            "set rng md5",
            "set rng mersenne",
            "set rng manual",
            "set rng random.org",
            NULL,
        };

        UserCommand(set_rng_cmds[i]);

    } else if (i == RNG_FILE && i != (unsigned int) rngCurrent) {
        filename = GTKFileSelect(_("Select file with dice"), NULL, NULL, NULL, GTK_FILE_CHOOSER_ACTION_OPEN);
        if (filename) {
            command = g_strconcat("set rng file \"", filename, "\"", NULL);
            UserCommand(command);
            g_free(command);
            g_free(filename);
        }
    }

    CHECKUPDATE(pow->pwRecordGames, fRecord, "set record %s");
    CHECKUPDATE(pow->pwDisplay, fDisplay, "set display %s");

    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjCache)) != GetEvalCacheSize()) {
        SetEvalCacheSize(u);
    }
#if defined(USE_MULTITHREAD)
    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjThreads)) != MT_GetNumThreads()) {
        sprintf(sz, "set threads %u", u);
        UserCommand(sz);
    }
#endif

    if (gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pow->pwAutoSaveTime)) != nAutoSaveTime) {
        sprintf(sz, "set autosave time %d", gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pow->pwAutoSaveTime)));
        UserCommand(sz);
    }

    CHECKUPDATE(pow->pwAutoSaveAnalysis, fAutoSaveAnalysis, "set autosave analysis %s");
    CHECKUPDATE(pow->pwAutoSaveRollout, fAutoSaveRollout, "set autosave rollout %s");
    CHECKUPDATE(pow->pwAutoSaveConfirmDelete, fAutoSaveConfirmDelete, "set autosave confirm %s");

    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjDelay)) != nDelay) {
        sprintf(sz, "set delay %u", u);
        UserCommand(sz);
    }

    if (pow->fChanged == 1) {
        sprintf(sz, "set seed %-20.0f", gtk_adjustment_get_value(pow->padjSeed));
        UserCommand(sz);
    }

    SetSoundSettings();

    CHECKUPDATE(pow->pwIllegal, fGUIIllegal, "set gui illegal %s");
    CHECKUPDATE(pow->pwUseDiceIcon, bd->rd->fDiceArea, "set gui dicearea %s");
    CHECKUPDATE(pow->pwShowIDs, fShowIDs, "set gui showids %s");
    CHECKUPDATE(pow->pwHigherDieFirst, fGUIHighDieFirst, "set gui highdiefirst %s");
    CHECKUPDATE(pow->pwSetWindowPos, fGUISetWindowPos, "set gui windowpositions %s");
    CHECKUPDATE(pow->pwGrayEdit, fGUIGrayEdit, "set gui grayedit %s");
    CHECKUPDATE(pow->pwDragTargetHelp, fGUIDragTargetHelp, "set gui dragtargethelp %s");
    {
#if defined(USE_BOARD3D)
        if (display_is_3d(bd->rd))
            updateDiceOccPos(bd, bd->bd3d);
        else
#endif
        if (gtk_widget_get_realized(pwBoard)) {
            board_free_pixmaps(bd);
            board_create_pixmaps(pwBoard, bd);
            gtk_widget_queue_draw(bd->drawing_area);
        }
    }
    switch (gtk_combo_box_get_active(GTK_COMBO_BOX(pow->pwShowPips))) {
    case GUI_SHOW_PIPS_NONE:
        if (gui_show_pips != GUI_SHOW_PIPS_NONE)
            UserCommand("set gui showpip none");
        break;
    case GUI_SHOW_PIPS_PIPS:
        if (gui_show_pips != GUI_SHOW_PIPS_PIPS)
            UserCommand("set gui showpip pips");
        break;
    case GUI_SHOW_PIPS_EPC:
        if (gui_show_pips != GUI_SHOW_PIPS_EPC)
            UserCommand("set gui showpip epc");
        break;
    case GUI_SHOW_PIPS_WASTAGE:
        if (gui_show_pips != GUI_SHOW_PIPS_WASTAGE)
            UserCommand("set gui showpip wastage");
        break;
    default:
        g_assert_not_reached();
    }


    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwAnimateNone))
        && animGUI != ANIMATE_NONE)
        UserCommand("set gui animation none");
    else if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwAnimateBlink))
             && animGUI != ANIMATE_BLINK)
        UserCommand("set gui animation blink");
    else if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwAnimateSlide))
             && animGUI != ANIMATE_SLIDE)
        UserCommand("set gui animation slide");

    if ((u = (unsigned int) gtk_adjustment_get_value(pow->padjSpeed)) != nGUIAnimSpeed) {
        sprintf(sz, "set gui animation speed %u", u);
        UserCommand(sz);
    }

    /* dice manipulation */

    n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwCheat));

    if (n != fCheat) {
        sprintf(sz, "set cheat enable %s", n ? "on" : "off");
        UserCommand(sz);
    }

    n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwSharkBite));
    if (n != fSharkBite)
        UserCommand(n ? "set sharkbite on" : "set sharkbite off");

    n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwReroll));
    if (n != fReroll)
        UserCommand(n ? "set reroll on" : "set reroll off");

    for (i = 0; i < 2; ++i) {
        u = gtk_combo_box_get_active(GTK_COMBO_BOX(pow->apwCheatRoll[i]));
        if (u != afCheatRoll[i]) {
            sprintf(sz, "set cheat player %u roll %u", i, u + 1);
            UserCommand(sz);
        }
    }

    CHECKUPDATE(pow->pwGotoFirstGame, fGotoFirstGame, "set gotofirstgame %s");
    CHECKUPDATE(pow->pwGameListStyles, fStyledGamelist, "set styledgamelist %s");
    CHECKUPDATE(pow->pwMarkedSamePlayer, fMarkedSamePlayer, "set markedsameplayer %s");


    newfolder = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(pow->pwDefaultSGFFolder));
    if (newfolder && (!default_sgf_folder || strcmp(newfolder, default_sgf_folder))) {
        tmp = g_strdup_printf("set sgf folder \"%s\"", newfolder);
        UserCommand(tmp);
        g_free(tmp);
    }
    g_free(newfolder);

    newfolder = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(pow->pwDefaultImportFolder));
    if (newfolder && (!default_import_folder || strcmp(newfolder, default_import_folder))) {
        tmp = g_strdup_printf("set import folder \"%s\"", newfolder);
        UserCommand(tmp);
        g_free(tmp);
    }
    g_free(newfolder);

    newfolder = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(pow->pwDefaultExportFolder));
    if (newfolder && (!default_export_folder || strcmp(newfolder, default_export_folder))) {
        tmp = g_strdup_printf("set export folder \"%s\"", newfolder);
        UserCommand(tmp);
        g_free(tmp);
    }
    g_free(newfolder);

    // g_message("DefaultPriority:%d",DefaultPriority);

    for (i = 0; i < NUM_PRIORITY; ++i){
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pow->pwPriority[i])) && DefaultPriority != (priority) i) {
            // g_message("ibefore: DefaultPriority:%d, i:%d, set priority nice %s",DefaultPriority,i, aszPriorityCommands[i]);
            sprintf(sz, "set priority nice %s", aszPriorityCommands[i]);
            UserCommand(sz);
            // g_message("after: DefaultPriority:%d, i:%d, set priority nice %s",DefaultPriority,i, aszPriorityCommands[i]);
            break;
        }
    }

    new_browser = gtk_entry_get_text(GTK_ENTRY(pow->pwWebBrowser));
    if (new_browser && (!get_web_browser() || strcmp(new_browser, get_web_browser()))) {
        tmp = g_strdup_printf("set browser \"%s\"", new_browser);
        UserCommand(tmp);
        g_free(tmp);
    }

    if (relPageActivated)
        RelationalSaveOptions();

    UserCommand("save settings");
    /* Destroy widget on exit */
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
OptionsSet(optionswidget * pow)
{
    unsigned int i;
    int f;

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoBearoff), fAutoBearoff);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoCrawford), fAutoCrawford);
    f = GetWarningEnabled(WARN_ENDGAME);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoEndGame), f);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoGame), fAutoGame);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoMove), fAutoMove);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwAutoRoll), fAutoRoll);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwTutor), fTutor);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwTutorCube), fTutorCube);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwTutorChequer), fTutorChequer);

    gtk_combo_box_set_active(GTK_COMBO_BOX(pow->pwTutorSkill), nTutorSkillCurrent);
    gtk_adjustment_set_value(pow->padjCubeBeaver, nBeavers);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwCubeUsecube), fCubeUse);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwCubeJacoby), fJacoby);
    gtk_adjustment_set_value(pow->padjCubeAutomatic, cAutoDoubles);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwCubeInvert), fInvertMET);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwGameClockwise), fClockwise);
    // gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwKeyName), fUseKeyNames);

    for (i = 0; i < NUM_VARIATIONS; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->apwVariations[i]), bgvDefault == (bgvariation) i);

    if (rngCurrent >= NUM_RNGS - 3)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->apwDice[rngCurrent]), TRUE);

    /* dice manipulation */

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwCheat), fCheat);
    if (fSharkBite)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwSharkBite), TRUE);
    if (fReroll)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwReroll), TRUE);

    for (i = 0; i < 2; ++i)
        gtk_combo_box_set_active(GTK_COMBO_BOX(pow->apwCheatRoll[i]), afCheatRoll[i]);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwOutputMWC), fOutputMWC);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwOutputGWC), fOutputWinPC);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwOutputMWCpst), fOutputMatchPC);

    gtk_adjustment_set_value(pow->padjDigits, fOutputDigits);


    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwConfStart), fConfirmNew);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwConfOverwrite), fConfirmSave);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwGotoFirstGame), fGotoFirstGame);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwGameListStyles), fStyledGamelist);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwMarkedSamePlayer), fMarkedSamePlayer);

    // g_message("DefaultPriority at display:%d",DefaultPriority);

    for (i = 0; i < NUM_PRIORITY; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pow->pwPriority[i]), DefaultPriority == (priority)i);

}

static void
OptionsPageChange(GtkNotebook * UNUSED(notebook), gpointer * UNUSED(page), gint tabNumber, gpointer UNUSED(data))
{
    if (tabNumber == relPage && !relPageActivated) {
        RelationalOptionsShown();
        relPageActivated = TRUE;
    }
}

/* the old Options window; title = the tab to open ("Display", "Cube", "Database" ...) or NULL for the first one */
extern void
GTKSetOptionsPage(const char *title)
{
    GtkWidget *pwDialog, *pwOptions;
    optionswidget ow;

    pwDialog = GTKCreateDialog(_("SHARK - General options"), DT_QUESTION,
                               NULL, DIALOG_FLAG_MODAL, G_CALLBACK(OptionsOK), &ow);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwOptions = OptionsPages(&ow));
    g_signal_connect(G_OBJECT(pwOptions), "switch-page", G_CALLBACK(OptionsPageChange), NULL);

    OptionsSet(&ow);
    if (title) {
        int i, n = gtk_notebook_get_n_pages(GTK_NOTEBOOK(pwOptions));

        gtk_widget_show_all(pwOptions);     /* a notebook only switches to pages that are visible */
        for (i = 0; i < n; i++) {
            const char *tab = gtk_notebook_get_tab_label_text(GTK_NOTEBOOK(pwOptions),
                                                              gtk_notebook_get_nth_page(GTK_NOTEBOOK(pwOptions), i));

            if (tab && !strcmp(tab, _(title))) {
                gtk_notebook_set_current_page(GTK_NOTEBOOK(pwOptions), i);
                break;
            }
        }
    }

    GTKRunDialog(pwDialog);
}

extern void
GTKSetOptions(void)
{
    GTKSetOptionsPage(NULL);
}

/* ======================================================================================================
 * New Settings dialog (Shark UI), built page by page.  Design: docs\ui\settings_dialog.html (draft 4).
 * Left: the categories; right: the page; below: Reset this page, Cancel, Apply.  Every control is read from the
 * current setting when the dialog opens and written back with the same commands as the old Options window, only
 * for the values that changed.  (Stage 1: General.  The other pages follow.)
 * ====================================================================================================== */
#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)

typedef struct {
    const char *name;           /* stack child name */
    const char *title;          /* in the list on the left */
    const char *lead;           /* one line under the page title */
} SettingsPageInfo;

static const SettingsPageInfo settingsPages[] = {
    {"general", N_("General"), N_("Speed of the program, sound and files.")},
    {"appearance", N_("Appearance"), N_("How the board looks.")},
    {"analysis", N_("Analysis"), N_("How matches are analyzed and how mistakes are rated.")},
    {"game", N_("Game"), N_("Rules, dice, and help while you play.")},
    {"advanced", N_("Advanced"), N_("Everything else.")},
};

static GtkWidget *pwSettingsWin = NULL;
static GtkWidget *pwSettingsStack = NULL;
static GtkAdjustment *padjSetCache = NULL, *padjSetThreads = NULL;
static GtkWidget *pwSetSound = NULL, *pwSetLangLabel = NULL, *pwSetFolder = NULL, *pwSetFull = NULL;
static char *szSetFolderLoaded = NULL;          /* the import folder as it was when the page was loaded */
/* Game page */
static GtkWidget *pwSetVariation = NULL, *apwSetDiceType[3] = { NULL, NULL, NULL },
    *pwSetDiceExplain[3] = { NULL, NULL, NULL };

/* the dice type that is set now: 0 = Normal, 1 = Shark Bite, 2 = Re-roll */
static int
SettingsDiceKind(void)
{
    return fSharkBite ? 1 : fReroll ? 2 : 0;
}

/* only the explanation of the chosen dice type is shown */
static void
SettingsShowDiceExplain(int kind)
{
    int i;

    for (i = 0; i < 3; i++)
        gtk_widget_set_visible(pwSetDiceExplain[i], i == kind);
}
static GtkWidget *pwSetManual = NULL, *pwSetManip = NULL, *pwSetHintSame = NULL, *pwSetHintAdv = NULL, *pwSetTutor = NULL, *pwSetTutorSkill = NULL;
static GtkWidget *pwSetUndo = NULL;
static GtkWidget *pwSetDiceNote = NULL, *pwSetManipButton = NULL;

/* The dice type (Normal / Shark Bite / Re-roll / manual dice / dice manipulation) can not be changed while a match is
 * in progress.  The Settings window is modal, so the match state can not change while it is open: the lock is
 * evaluated whenever the page is loaded (opening, Reset). */
static gboolean
SettingsDiceLocked(void)
{
    if (fX && GTKInReviewMode())        /* a finished match or an opened file */
        return FALSE;
    return DiceTypeLocked() ? TRUE : FALSE;
}

static void
SettingsDiceLockRefresh(void)
{
    gboolean fFree = !SettingsDiceLocked();
    int i;

    for (i = 0; i < 3; i++) {
        if (apwSetDiceType[i])
            gtk_widget_set_sensitive(apwSetDiceType[i], fFree);
        if (pwSetDiceExplain[i])
            gtk_widget_set_sensitive(pwSetDiceExplain[i], fFree);
    }
    if (pwSetManual)
        gtk_widget_set_sensitive(pwSetManual, fFree);
    if (pwSetManip)
        gtk_widget_set_sensitive(pwSetManip, fFree);
    if (pwSetManipButton)
        gtk_widget_set_sensitive(pwSetManipButton, fFree);
    if (pwSetDiceNote)
        gtk_widget_set_visible(pwSetDiceNote, !fFree);
}
/* Appearance page */
#define MAX_SET_DESIGNS 256
static int nSetDesign = -1;                     /* design chosen in this dialog (-1 = keep the current one) */
static int anSetFav[4] = { -1, -1, -1, -1 };    /* the four favourite designs */
static int nSetFav = 0;
static GtkWidget *pwSetFavBox = NULL, *pwSetPips = NULL, *pwSetMoreBox = NULL, *pwSetSharkBox = NULL;
static GtkWidget *apwSetStar[MAX_SET_DESIGNS];
static gboolean fSetMoreFilled = FALSE;
/* Analysis page */
static GtkWidget *pwSetLevel = NULL, *pwSetLevelText = NULL, *pwSetTrials = NULL, *pwSetMovesShown = NULL;
static GtkWidget *apwSetSkill[3] = { NULL, NULL, NULL }, *apwSetLuck[2] = { NULL, NULL };
static const int anSetMovesChoices[] = { 3, 5, 10, 0 };   /* 0 = all */
static int anSetVariation[NUM_VARIATIONS];     /* Game page: combo row -> variation */
static int nSetVariations = 0;
static gboolean fSetBusy = FALSE;   /* a handler is changing other controls: do not react again */
static void SettingsDesignsLoad(void);
static char *SettingsFavString(void);

static GtkWidget *
SettingsSection(const char *title)
{
    GtkWidget *l = gtk_label_new(title);

    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-section");
    return l;
}

static void
SettingsHelpLinkClicked(GtkWidget * UNUSED(pw), gpointer topic)
{
    GTKOpenSharkHelp((const char *) topic);     /* "page.html#anchor" in the Help pages */
}

/* a section title with a small round "?" next to it that opens the matching Help section */
static GtkWidget *
SettingsSectionHelp(const char *title, const char *topic)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget *b = gtk_button_new_with_label("?");

    gtk_box_pack_start(GTK_BOX(box), SettingsSection(title), FALSE, FALSE, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "gnubg-set-help");
    gtk_widget_set_tooltip_text(b, _("Open Help"));
    gtk_widget_set_valign(b, GTK_ALIGN_END);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    g_signal_connect(b, "clicked", G_CALLBACK(SettingsHelpLinkClicked), (gpointer) topic);
    gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 8);
    return box;
}

/* one row: title and a small grey explanation on the left, the control on the right */
static GtkWidget *
SettingsRow(const char *title, const char *explain, GtkWidget * control)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *l = gtk_label_new(title);

    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-title");
    gtk_box_pack_start(GTK_BOX(left), l, FALSE, FALSE, 0);
    if (explain && *explain) {
        l = gtk_label_new(explain);
        gtk_label_set_xalign(GTK_LABEL(l), 0);
        gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(l), 52);
        gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-explain");
        gtk_box_pack_start(GTK_BOX(left), l, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(row), left, TRUE, TRUE, 0);
    gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(row), control, FALSE, FALSE, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(row), "gnubg-set-row");
    return row;
}

static char *
SettingsCacheString(GtkScale * UNUSED(scale), gdouble value)
{
    return g_strdup_printf("%i MB", GetCacheMB((int) value));
}

static void
SettingsCacheChanged(GtkRange * range, gpointer p)
{
    char *s = SettingsCacheString(NULL, gtk_range_get_value(range));

    gtk_label_set_text(GTK_LABEL(p), s);
    g_free(s);
}

static const char *
SettingsLanguageText(void)
{
    return (szLang && *szLang && strcmp(szLang, "system") != 0) ? szLang : _("System default");
}

static void
SettingsChangeLanguageClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKLanguageDialog();        /* the existing flag dialog */
    if (pwSetLangLabel)
        gtk_label_set_text(GTK_LABEL(pwSetLangLabel), SettingsLanguageText());
}

/* put the current settings into the controls of all pages (also used by "Reset this page") */
static void
SettingsLoad(void)
{
    if (padjSetCache)
        gtk_adjustment_set_value(padjSetCache, GetEvalCacheSize());
#if defined(USE_MULTITHREAD)
    if (padjSetThreads)
        gtk_adjustment_set_value(padjSetThreads, MT_GetNumThreads());
#endif
    if (pwSetSound)
        gtk_switch_set_active(GTK_SWITCH(pwSetSound), fSound != 0);
    if (pwSetFull)
        gtk_switch_set_active(GTK_SWITCH(pwSetFull), fFullScreen != 0);
    if (pwSetLangLabel)
        gtk_label_set_text(GTK_LABEL(pwSetLangLabel), SettingsLanguageText());
    if (pwSetFolder) {
        /* "." (the old default: wherever the program was started) is shown as the Documents folder */
        const char *dir = default_import_folder;

        if (!dir || !*dir || !strcmp(dir, ".") || !g_file_test(dir, G_FILE_TEST_IS_DIR))
            dir = g_get_user_special_dir(G_USER_DIRECTORY_DOCUMENTS);
        if (!dir)
            dir = g_get_home_dir();
        gtk_file_chooser_set_filename(GTK_FILE_CHOOSER(pwSetFolder), dir);
        g_free(szSetFolderLoaded);
        szSetFolderLoaded = g_strdup(default_import_folder);    /* what was set; "." differs from the shown folder */
    }

    /* Game page */
    fSetBusy = TRUE;
    if (pwSetVariation) {
        int i;

        for (i = 0; i < nSetVariations; i++)
            if (anSetVariation[i] == (int) bgvDefault)
                gtk_combo_box_set_active(GTK_COMBO_BOX(pwSetVariation), i);
    }
    if (apwSetDiceType[0]) {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwSetDiceType[SettingsDiceKind()]), TRUE);
        SettingsShowDiceExplain(SettingsDiceKind());
    }
    if (pwSetManual)
        gtk_switch_set_active(GTK_SWITCH(pwSetManual), rngCurrent == RNG_MANUAL);
    if (pwSetManip)
        gtk_switch_set_active(GTK_SWITCH(pwSetManip), fCheat != 0);
    SettingsDiceLockRefresh();
    if (pwSetUndo)
        gtk_combo_box_set_active(GTK_COMBO_BOX(pwSetUndo), fGUIUndoStep ? 1 : 0);
    if (pwSetHintSame)
        gtk_switch_set_active(GTK_SWITCH(pwSetHintSame), fEvalSameAsAnalysis != 0);
    if (pwSetTutor)
        gtk_switch_set_active(GTK_SWITCH(pwSetTutor), fTutor != 0);
    if (pwSetTutorSkill) {
        gtk_combo_box_set_active(GTK_COMBO_BOX(pwSetTutorSkill), nTutorSkillCurrent);
        gtk_widget_set_sensitive(pwSetTutorSkill, fTutor != 0);
    }
    fSetBusy = FALSE;

    /* Analysis page */
    if (pwSetLevel) {
        int row = GTKAnalysisLevelLoad(pwSetLevel);
        const char *txt = GTKAnalysisLevelText(row);

        gtk_label_set_text(GTK_LABEL(pwSetLevelText), txt ? txt : "");
    }
    if (pwSetTrials)
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(pwSetTrials), rcRollout.nTrials);
    if (pwSetMovesShown) {
        int i, iShown = 0;

        for (i = 0; i < (int) G_N_ELEMENTS(anSetMovesChoices); i++)
            if (anSetMovesChoices[i] == nAnalysisMovesShown)
                iShown = i;
        gtk_combo_box_set_active(GTK_COMBO_BOX(pwSetMovesShown), iShown);
    }
    if (apwSetSkill[0]) {
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(apwSetSkill[0]), arSkillLevel[SKILL_DOUBTFUL]);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(apwSetSkill[1]), arSkillLevel[SKILL_BAD]);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(apwSetSkill[2]), arSkillLevel[SKILL_VERYBAD]);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(apwSetLuck[0]), arLuckLevel[LUCK_GOOD]);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(apwSetLuck[1]), arLuckLevel[LUCK_VERYGOOD]);
    }

    /* Appearance page */
    if (pwSetPips) {
        gtk_combo_box_set_active(GTK_COMBO_BOX(pwSetPips), MIN((int) gui_show_pips, (int) GUI_SHOW_PIPS_EPC));
        SettingsDesignsLoad();
    }
}

/* write back what changed */
static void
SettingsApply(void)
{
    unsigned int u;
    char sz[64];
    int f;

    outputoff();                /* no "Settings saved" message boxes */
    if ((u = (unsigned int) gtk_adjustment_get_value(padjSetCache)) != (unsigned int) GetEvalCacheSize())
        SetEvalCacheSize(u);
#if defined(USE_MULTITHREAD)
    if ((u = (unsigned int) gtk_adjustment_get_value(padjSetThreads)) != (unsigned int) MT_GetNumThreads()) {
        sprintf(sz, "set threads %u", u);
        UserCommand(sz);
    }
#endif
    f = gtk_switch_get_active(GTK_SWITCH(pwSetSound));
    if (f != (fSound != 0)) {
        sprintf(sz, "set sound enable %s", f ? "on" : "off");
        UserCommand(sz);
    }
    if (pwSetFolder) {
        /* one folder for Open and Save (the old Options window still has separate import / sgf / export folders) */
        char *dir = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(pwSetFolder));

        /* only when the choice differs from what the dialog loaded (otherwise a different Save folder of the
         * old Options window would be overwritten by pressing OK for another reason) */
        if (dir && *dir && g_strcmp0(dir, szSetFolderLoaded) != 0) {
            char *cmd = g_strdup_printf("set import folder \"%s\"", dir);

            UserCommand(cmd);
            g_free(cmd);
            cmd = g_strdup_printf("set sgf folder \"%s\"", dir);
            UserCommand(cmd);
            g_free(cmd);
            GTKFileResetFolders();      /* the Open window starts in the new folder again */
        }
        g_free(dir);
    }

    /* Appearance page */
    if (pwSetFull && (gtk_switch_get_active(GTK_SWITCH(pwSetFull)) != 0) != (fFullScreen != 0))
        FullScreenMode(gtk_switch_get_active(GTK_SWITCH(pwSetFull)));
    if (pwSetPips) {
        static const char *const aszPipsCmd[N_GUI_SHOW_PIPS] = { "set gui showpips none", "set gui showpips pips",
            "set gui showpips epc", "set gui showpips wastage"
        };
        int n = gtk_combo_box_get_active(GTK_COMBO_BOX(pwSetPips));
        char *fav;

        if (n >= 0 && n < (int) N_GUI_SHOW_PIPS && n != (int) gui_show_pips)
            UserCommand(aszPipsCmd[n]);
        if (nSetDesign >= 0 && nSetDesign != GTKBoardDesignCurrent())
            GTKBoardDesignApply(nSetDesign);
        fav = SettingsFavString();
        if (*fav && strcmp(fav, szGUIFavouriteBoards)) {
            char *cmd = g_strdup_printf("set gui favouriteboards %s", fav);

            UserCommand(cmd);
            g_free(cmd);
        }
        g_free(fav);
    }

    /* Analysis page */
    if (pwSetLevel) {
        unsigned int nt;
        int row, i;
        gchar buf[G_ASCII_DTOSTR_BUF_SIZE];
        static const char *const aszSkillCmd[3] = { "set analysis threshold doubtful %s", "set analysis threshold bad %s",
            "set analysis threshold verybad %s"
        };
        static const skilltype askill[3] = { SKILL_DOUBTFUL, SKILL_BAD, SKILL_VERYBAD };

        GTKAnalysisLevelApply(pwSetLevel);
        nt = (unsigned int) gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(pwSetTrials));
        if (nt != (unsigned int) rcRollout.nTrials) {
            sprintf(sz, "set rollout trials %u", nt);
            UserCommand(sz);
        }
        row = gtk_combo_box_get_active(GTK_COMBO_BOX(pwSetMovesShown));
        if (row >= 0 && row < (int) G_N_ELEMENTS(anSetMovesChoices) && anSetMovesChoices[row] != nAnalysisMovesShown) {
            if (anSetMovesChoices[row])
                sprintf(sz, "set gui analysismoves %d", anSetMovesChoices[row]);
            else
                strcpy(sz, "set gui analysismoves all");
            UserCommand(sz);
        }
        for (i = 0; i < 3; i++) {
            double v = gtk_spin_button_get_value(GTK_SPIN_BUTTON(apwSetSkill[i]));

            if ((float) v != arSkillLevel[askill[i]]) {
                char cmd[128];

                sprintf(cmd, aszSkillCmd[i], g_ascii_formatd(buf, G_ASCII_DTOSTR_BUF_SIZE, "%0.3f", v));
                UserCommand(cmd);
            }
        }
        /* lucky and unlucky share one box (and very lucky / very unlucky) */
        for (i = 0; i < 2; i++) {
            double v = gtk_spin_button_get_value(GTK_SPIN_BUTTON(apwSetLuck[i]));
            const lucktype lGood = i ? LUCK_VERYGOOD : LUCK_GOOD, lBad = i ? LUCK_VERYBAD : LUCK_BAD;
            const char *szGood = i ? "verylucky" : "lucky", *szBad = i ? "veryunlucky" : "unlucky";
            char cmd[128];

            if ((float) v != arLuckLevel[lGood]) {
                sprintf(cmd, "set analysis threshold %s %s", szGood, g_ascii_formatd(buf, G_ASCII_DTOSTR_BUF_SIZE, "%0.3f", v));
                UserCommand(cmd);
            }
            if ((float) v != arLuckLevel[lBad]) {
                sprintf(cmd, "set analysis threshold %s %s", szBad, g_ascii_formatd(buf, G_ASCII_DTOSTR_BUF_SIZE, "%0.3f", v));
                UserCommand(cmd);
            }
        }
    }

    /* Game page */
    if (pwSetVariation) {
        int row = gtk_combo_box_get_active(GTK_COMBO_BOX(pwSetVariation));

        if (row >= 0 && row < nSetVariations && anSetVariation[row] != (int) bgvDefault) {
            sprintf(sz, "set variation %s", aszVariationCommands[anSetVariation[row]]);
            UserCommand(sz);
        }
        /* dice: Shark Bite, manual dice and dice manipulation exclude each other (not changeable during a match) */
        if (!SettingsDiceLocked()) {
            f = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(apwSetDiceType[1]));
            if (f != (fSharkBite != 0))
                UserCommand(f ? "set sharkbite on" : "set sharkbite off");
            f = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(apwSetDiceType[2]));
            if (f != (fReroll != 0))
                UserCommand(f ? "set reroll on" : "set reroll off");
            f = gtk_switch_get_active(GTK_SWITCH(pwSetManual));
            if (f && rngCurrent != RNG_MANUAL)
                UserCommand("set rng manual");
            else if (!f && rngCurrent == RNG_MANUAL)
                UserCommand("set rng isaac");
            /* dice manipulation (its rolls are chosen in the old Dice window, Options button) */
            f = gtk_switch_get_active(GTK_SWITCH(pwSetManip));
            if (f != (fCheat != 0))
                UserCommand(f ? "set cheat enable on" : "set cheat enable off");
        }
        /* undo: all the checker moves at once or one at a time */
        f = gtk_combo_box_get_active(GTK_COMBO_BOX(pwSetUndo)) == 1;
        if (f != (fGUIUndoStep != 0))
            UserCommand(f ? "set gui undostep on" : "set gui undostep off");
        /* hint and tutor */
        f = gtk_switch_get_active(GTK_SWITCH(pwSetHintSame));
        if (f != (fEvalSameAsAnalysis != 0)) {
            sprintf(sz, "set eval sameasanalysis %s", f ? "yes" : "no");
            UserCommand(sz);
        }
        f = gtk_switch_get_active(GTK_SWITCH(pwSetTutor));
        if (f != (fTutor != 0)) {
            sprintf(sz, "set tutor mode %s", f ? "on" : "off");
            UserCommand(sz);
        }
        {
            int s = gtk_combo_box_get_active(GTK_COMBO_BOX(pwSetTutorSkill));
            static const char *const aszSkillCmd[3] = { "set tutor skill doubtful", "set tutor skill bad",
                "set tutor skill very bad"
            };

            if (s >= 0 && s < 3 && s != nTutorSkillCurrent)
                UserCommand(aszSkillCmd[s]);
        }
    }
    UserCommand("save settings");
    outputon();
}

/* ---- Game page ---- */

static void
SettingsDiceTypeToggled(GtkToggleButton * tb, gpointer UNUSED(p))
{
    int kind = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(apwSetDiceType[1])) ? 1
        : gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(apwSetDiceType[2])) ? 2 : 0;

    if (fSetBusy || !gtk_toggle_button_get_active(tb))
        return;
    SettingsShowDiceExplain(kind);
    if (kind) {                 /* one dice source at a time */
        fSetBusy = TRUE;
        gtk_switch_set_active(GTK_SWITCH(pwSetManual), FALSE);
        gtk_switch_set_active(GTK_SWITCH(pwSetManip), FALSE);
        fSetBusy = FALSE;
    }
}

/* Manual dice and dice manipulation exclude each other (and Shark Bite excludes both): switching one on
 * switches the others off */
static gboolean
SettingsManualSwitched(GtkSwitch * sw, gboolean state, gpointer UNUSED(p))
{
    if (!fSetBusy && state) {
        fSetBusy = TRUE;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwSetDiceType[0]), TRUE);
        SettingsShowDiceExplain(0);
        gtk_switch_set_active(GTK_SWITCH(pwSetManip), FALSE);
        fSetBusy = FALSE;
    }
    gtk_switch_set_state(sw, state);
    return TRUE;
}

static gboolean
SettingsManipSwitched(GtkSwitch * sw, gboolean state, gpointer UNUSED(p))
{
    if (!fSetBusy && state) {
        fSetBusy = TRUE;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwSetDiceType[0]), TRUE);
        SettingsShowDiceExplain(0);
        gtk_switch_set_active(GTK_SWITCH(pwSetManual), FALSE);
        fSetBusy = FALSE;
    }
    gtk_switch_set_state(sw, state);
    return TRUE;
}

/* the small window of the dice manipulation: which roll each player always gets */
static void
SettingsManipOK(GtkWidget * pw, GtkWidget ** apwRoll)
{
    char sz[64];
    int i;

    outputoff();
    for (i = 0; i < 2; i++) {
        int u = gtk_combo_box_get_active(GTK_COMBO_BOX(apwRoll[i]));

        if (u >= 0 && (unsigned int) u != (unsigned int) afCheatRoll[i]) {
            sprintf(sz, "set cheat player %d roll %d", i, u + 1);
            UserCommand(sz);
        }
    }
    UserCommand("save settings");
    outputon();
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
SettingsManipDialog(GtkWidget * parent)
{
    static const char *const aszRoll[] = {
        N_("best"), N_("second best"), N_("third best"), N_("4th best"), N_("5th best"), N_("6th best"),
        N_("7th best"), N_("8th best"), N_("9th best"), N_("10th best"), N_("median"), N_("10th worst"),
        N_("9th worst"), N_("8th worst"), N_("7th worst"), N_("6th worst"), N_("5th worst"), N_("4th worst"),
        N_("third worst"), N_("second worst"), N_("worst")
    };
    static GtkWidget *apwRoll[2];
    GtkWidget *pwDialog, *box, *row;
    int i, j;

    pwDialog = GTKCreateDialog(_("Dice manipulation"), DT_QUESTION, parent, DIALOG_FLAG_MODAL, G_CALLBACK(SettingsManipOK),
                               apwRoll);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    for (i = 0; i < 2; i++) {
        char *s = g_strdup_printf(_("roll for player %s."), ap[i].szName);

        row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_box_pack_start(GTK_BOX(row), gtk_label_new(_("Always roll the ")), FALSE, FALSE, 0);
        apwRoll[i] = gtk_combo_box_text_new();
        for (j = 0; j < (int) G_N_ELEMENTS(aszRoll); j++)
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(apwRoll[i]), gettext(aszRoll[j]));
        gtk_combo_box_set_wrap_width(GTK_COMBO_BOX(apwRoll[i]), 3);     /* drops down as a grid below the box */
        gtk_combo_box_set_active(GTK_COMBO_BOX(apwRoll[i]), (int) afCheatRoll[i]);
        gtk_box_pack_start(GTK_BOX(row), apwRoll[i], FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(row), gtk_label_new(s), FALSE, FALSE, 0);
        g_free(s);
        gtk_box_pack_start(GTK_BOX(box), row, FALSE, FALSE, 0);
    }
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), box);
    GTKRunDialog(pwDialog);
}

static void
SettingsManipClicked(GtkWidget * pw, gpointer UNUSED(p))
{
    /* the switch is applied first, so the old window opens with dice manipulation as it is shown here */
    if (gtk_switch_get_active(GTK_SWITCH(pwSetManip)) != (fCheat != 0)) {
        outputoff();
        UserCommand(gtk_switch_get_active(GTK_SWITCH(pwSetManip)) ? "set cheat enable on" : "set cheat enable off");
        outputon();
    }
    SettingsManipDialog(pw);    /* only the two roll choices, not the whole old Options window */
    /* the old window may have changed the dice source: the switches follow what is set now */
    fSetBusy = TRUE;
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwSetDiceType[SettingsDiceKind()]), TRUE);
    SettingsShowDiceExplain(SettingsDiceKind());
    gtk_switch_set_active(GTK_SWITCH(pwSetManual), rngCurrent == RNG_MANUAL);
    gtk_switch_set_active(GTK_SWITCH(pwSetManip), fCheat != 0);
    fSetBusy = FALSE;
}

static gboolean
SettingsTutorSwitched(GtkSwitch * sw, gboolean state, gpointer UNUSED(p))
{
    if (pwSetTutorSkill)
        gtk_widget_set_sensitive(pwSetTutorSkill, state);
    gtk_switch_set_state(sw, state);
    return TRUE;
}

static void
SettingsHintAdvancedClicked(GtkWidget * pw, gpointer UNUSED(p))
{
    GTKHintAdvanced(pw);        /* only the table of the hint / tutor level */
}

/* the hint / tutor table can be opened only while hint and tutor have a level of their own */
static gboolean
SettingsHintSameSwitched(GtkSwitch * sw, gboolean state, gpointer UNUSED(p))
{
    if (pwSetHintAdv)
        gtk_widget_set_sensitive(pwSetHintAdv, !state);
    gtk_switch_set_state(sw, state);
    return TRUE;
}

static GtkWidget *
SettingsNote(const char *text)
{
    GtkWidget *l = gtk_label_new(text);

    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-note");
    gtk_widget_set_valign(l, GTK_ALIGN_CENTER);
    return l;
}

static void
SettingsHelpClicked(gpointer UNUSED(p))
{
    GTKOpenSharkHelp(NULL);
}

static GtkWidget *
SettingsPageGame(void)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *w, *box, *seg;
    static const char *const aszSkill[3] = { N_("Minor mistake"), N_("Mistake"), N_("Blunder") };
    char *s;
    int i;

    /* variation */
    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("VARIATION")), FALSE, FALSE, 0);
    pwSetVariation = gtk_combo_box_text_new();
    nSetVariations = 0;
    for (i = 0; i < NUM_VARIATIONS; i++) {
        if (i >= VARIATION_HYPERGAMMON_1 && apbcHyper[i - VARIATION_HYPERGAMMON_1] == NULL)
            continue;           /* its database is not available */
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwSetVariation), gettext(aszVariations[i]));
        anSetVariation[nSetVariations++] = i;
    }
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Variation"), _("Standard backgammon, Nackgammon and others."), pwSetVariation),
                       FALSE, FALSE, 0);

    /* dice */
    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("DICE"), "04-shark-bite.html#rules"), FALSE, FALSE, 0);
    seg = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(seg), "linked");
    apwSetDiceType[0] = gtk_radio_button_new_with_label(NULL, _("Normal"));
    apwSetDiceType[1] = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(apwSetDiceType[0]),
                                                                    _("Shark Bite"));
    apwSetDiceType[2] = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(apwSetDiceType[0]), _("Re-roll"));
    for (i = 0; i < 3; i++) {
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(apwSetDiceType[i]), FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(apwSetDiceType[i]), "gnubg-set-seg");
        gtk_box_pack_start(GTK_BOX(seg), apwSetDiceType[i], FALSE, FALSE, 0);
        g_signal_connect(apwSetDiceType[i], "toggled", G_CALLBACK(SettingsDiceTypeToggled), NULL);
    }
    gtk_box_pack_start(GTK_BOX(page), SettingsRow(_("Dice type"), NULL, seg), FALSE, FALSE, 0);
    pwSetDiceNote = SettingsNote(_("The dice type can not be changed during a match."));
    gtk_widget_set_no_show_all(pwSetDiceNote, TRUE);
    gtk_box_pack_start(GTK_BOX(page), pwSetDiceNote, FALSE, FALSE, 0);
    pwSetDiceExplain[0] = gtk_label_new(NULL);
    pwSetDiceExplain[1] = gtk_label_new(NULL);
    pwSetDiceExplain[2] = gtk_label_new(NULL);
    s = g_strdup_printf("<b>%s</b> %s", _("Normal."),
                        _("The dice come from a random number generator (RNG), like real dice."));
    gtk_label_set_markup(GTK_LABEL(pwSetDiceExplain[0]), s);
    g_free(s);
    s = g_strdup_printf("<b>%s</b> %s", _("Shark Bite."), _("Punishes mistakes and blunders."));
    gtk_label_set_markup(GTK_LABEL(pwSetDiceExplain[1]), s);
    g_free(s);
    s = g_strdup_printf("<b>%s</b> %s", _("Re-roll."),
                        _("After rolling, you may throw the dice away and roll again, 3 times per player in each game."));
    gtk_label_set_markup(GTK_LABEL(pwSetDiceExplain[2]), s);
    g_free(s);
    for (i = 0; i < 3; i++) {
        gtk_widget_set_halign(pwSetDiceExplain[i], GTK_ALIGN_START);
        gtk_label_set_xalign(GTK_LABEL(pwSetDiceExplain[i]), 0);
        gtk_style_context_add_class(gtk_widget_get_style_context(pwSetDiceExplain[i]), "gnubg-set-dicebox");
        gtk_widget_set_no_show_all(pwSetDiceExplain[i], TRUE);
        gtk_box_pack_start(GTK_BOX(page), pwSetDiceExplain[i], FALSE, FALSE, 4);
    }

    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("FOR FUN")), FALSE, FALSE, 0);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(box), SettingsNote(_("Off in rated matches")), FALSE, FALSE, 0);
    pwSetManual = gtk_switch_new();
    g_signal_connect(pwSetManual, "state-set", G_CALLBACK(SettingsManualSwitched), NULL);
    gtk_widget_set_valign(pwSetManual, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(box), pwSetManual, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), SettingsRow(_("Manual dice"), _("Type the dice yourself."), box), FALSE, FALSE, 0);

    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(box), SettingsNote(_("Off in rated matches")), FALSE, FALSE, 0);
    pwSetManip = gtk_switch_new();
    g_signal_connect(pwSetManip, "state-set", G_CALLBACK(SettingsManipSwitched), NULL);
    gtk_widget_set_valign(pwSetManip, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(box), pwSetManip, FALSE, FALSE, 0);
    w = gtk_button_new_with_label(_("Options"));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsManipClicked), NULL);
    pwSetManipButton = w;
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Dice manipulation"), _("Choose the rolls with Options. Off when Manual dice is on."),
                                   box), FALSE, FALSE, 0);

    /* undo */
    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("UNDO")), FALSE, FALSE, 0);
    pwSetUndo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwSetUndo), _("All moves at once"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwSetUndo), _("One checker at a time"));
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Undo takes back"),
                                   _("A move you have made but not played yet. One checker at a time works while "
                                     "Auto confirm is off."), pwSetUndo), FALSE, FALSE, 0);

    /* hint and tutor */
    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("HINT AND TUTOR"), "05-analysis.html#hint-tutor"), FALSE, FALSE, 0);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    pwSetHintSame = gtk_switch_new();
    gtk_widget_set_valign(pwSetHintSame, GTK_ALIGN_CENTER);
    g_signal_connect(pwSetHintSame, "state-set", G_CALLBACK(SettingsHintSameSwitched), NULL);
    gtk_box_pack_start(GTK_BOX(box), pwSetHintSame, FALSE, FALSE, 0);
    w = pwSetHintAdv = gtk_button_new_with_label(_("Advanced..."));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsHintAdvancedClicked), NULL);
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Hint and tutor use the analysis level"),
                                   _("On: same level as the analysis. Off: their own level (set under Advanced)."), box),
                       FALSE, FALSE, 0);

    pwSetTutor = gtk_switch_new();
    g_signal_connect(pwSetTutor, "state-set", G_CALLBACK(SettingsTutorSwitched), NULL);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Tutor"), _("Warns you before you play a bad move."), pwSetTutor), FALSE, FALSE, 0);
    pwSetTutorSkill = gtk_combo_box_text_new();
    for (i = 0; i < 3; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwSetTutorSkill), gettext(aszSkill[i]));
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Tutor warns from"), _("The smallest kind of mistake the tutor speaks up about."),
                                   pwSetTutorSkill), FALSE, FALSE, 0);

    /* help */
    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("HELP")), FALSE, FALSE, 0);
    w = gtk_button_new_with_label(_("Open Help"));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect_swapped(w, "clicked", G_CALLBACK(SettingsHelpClicked), NULL);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Help"), _("Opens the Shark Help pages in your web browser."), w), FALSE, FALSE, 0);

    SettingsLoad();
    return page;
}

static GtkWidget *
SettingsPageGeneral(void)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *w, *box, *scale;

    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("PERFORMANCE")), FALSE, FALSE, 0);

    padjSetCache = GTK_ADJUSTMENT(gtk_adjustment_new(GetEvalCacheSize(), 0, CACHE_SIZE_GUIMAX - 16, 1, 1, 0));
    scale = gtk_scale_new(GTK_ORIENTATION_HORIZONTAL, padjSetCache);
    gtk_widget_set_size_request(scale, 220, -1);
    gtk_scale_set_draw_value(GTK_SCALE(scale), FALSE);
    gtk_scale_set_digits(GTK_SCALE(scale), 0);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(_("Small")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), scale, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(_("Large")), FALSE, FALSE, 0);
    w = gtk_label_new(NULL);
    gtk_widget_set_size_request(w, 80, -1);
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-value");
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(scale), "value-label", w);
    {
        char *s = SettingsCacheString(NULL, GetEvalCacheSize());

        gtk_label_set_text(GTK_LABEL(w), s);
        g_free(s);
    }
    g_signal_connect(scale, "value-changed", G_CALLBACK(SettingsCacheChanged), w);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Evaluation cache"),
                                   _("Memory the program uses to remember positions it has already evaluated. "
                                     "Larger = faster, up to a point."), box), FALSE, FALSE, 0);

#if defined(USE_MULTITHREAD)
    padjSetThreads = GTK_ADJUSTMENT(gtk_adjustment_new(MT_GetNumThreads(), 1,
                                                       MIN(MAX_NUMTHREADS, g_get_num_processors()), 1, 1, 0));
    w = gtk_spin_button_new(padjSetThreads, 1, 0);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(w), TRUE);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Evaluation threads"),
                                   _("How many processor cores analysis and bots may use."), w), FALSE, FALSE, 0);
#endif

    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("SOUND")), FALSE, FALSE, 0);
    pwSetSound = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(pwSetSound), fSound != 0);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Sound"), _("All program sounds on or off (also in the left menu)."), pwSetSound),
                       FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("FILES"), "10-files.html#folder"), FALSE, FALSE, 0);
    pwSetFolder = gtk_file_chooser_button_new(_("Select folder"), GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER);
    gtk_widget_set_size_request(pwSetFolder, 260, -1);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Matches folder"),
                                   _("The folder where the Open and Save windows start."), pwSetFolder),
                       FALSE, FALSE, 0);

#if SHARK_SHOW_LANGUAGE_SETTING
    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("LANGUAGE")), FALSE, FALSE, 0);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    pwSetLangLabel = gtk_label_new(SettingsLanguageText());
    gtk_style_context_add_class(gtk_widget_get_style_context(pwSetLangLabel), "gnubg-set-value");
    gtk_box_pack_start(GTK_BOX(box), pwSetLangLabel, FALSE, FALSE, 0);
    w = gtk_button_new_with_label(_("Change..."));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsChangeLanguageClicked), NULL);
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Language"), _("The program restarts to change the language."), box),
                       FALSE, FALSE, 0);
#endif
    return page;
}

/* ---- Appearance page ---- */

#include "gtk/gtkprefs.h"

static void
SettingsMarkDesigns(void)
{
    GList *kids, *l;
    int i;

    kids = pwSetFavBox ? gtk_container_get_children(GTK_CONTAINER(pwSetFavBox)) : NULL;
    for (l = kids; l; l = l->next) {
        GtkWidget *card = gtk_bin_get_child(GTK_BIN(l->data));      /* flow box child -> button */
        int idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(card), "design")) - 1;
        GtkStyleContext *sc = gtk_widget_get_style_context(card);

        if (idx == nSetDesign)
            gtk_style_context_add_class(sc, "gnubg-set-board-on");
        else
            gtk_style_context_remove_class(sc, "gnubg-set-board-on");
    }
    g_list_free(kids);
    for (i = 0; i < 2; i++) {   /* the Shark boards and the GNU boards of the More designs page */
        GtkWidget *fb = i ? pwSetMoreBox : pwSetSharkBox;

        kids = fb ? gtk_container_get_children(GTK_CONTAINER(fb)) : NULL;
        for (l = kids; l; l = l->next) {
            GtkWidget *cell = gtk_bin_get_child(GTK_BIN(l->data));  /* flow box child -> vbox */
            GList *c = gtk_container_get_children(GTK_CONTAINER(cell));
            GtkWidget *card = c ? c->data : NULL;
            int idx = card ? GPOINTER_TO_INT(g_object_get_data(G_OBJECT(card), "design")) - 1 : -2;
            GtkStyleContext *sc;

            g_list_free(c);
            if (!card)
                continue;
            sc = gtk_widget_get_style_context(card);
            if (idx == nSetDesign)
                gtk_style_context_add_class(sc, "gnubg-set-board-on");
            else
                gtk_style_context_remove_class(sc, "gnubg-set-board-on");
        }
        g_list_free(kids);
    }
}

static void
SettingsCardClicked(GtkWidget * btn, gpointer UNUSED(p))
{
    nSetDesign = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "design")) - 1;
    SettingsMarkDesigns();
}

/* a picture of the design with its name below, as a button */
static GtkWidget *
SettingsDesignCard(int idx, int width)
{
    GtkWidget *btn = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GdkPixbuf *pb = GTKBoardDesignThumb(idx, width);
    GtkWidget *img = gtk_image_new_from_pixbuf(pb);
    GtkWidget *l = gtk_label_new(GTKBoardDesignTitle(idx));

    if (pb)
        g_object_unref(pb);
    gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_END);
    gtk_label_set_max_width_chars(GTK_LABEL(l), 18);
    gtk_box_pack_start(GTK_BOX(box), img, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(btn), box);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-set-board");
    g_object_set_data(G_OBJECT(btn), "design", GINT_TO_POINTER(idx + 1));
    g_signal_connect(btn, "clicked", G_CALLBACK(SettingsCardClicked), NULL);
    return btn;
}

static void
SettingsRebuildFavourites(void)
{
    GList *kids, *l;
    int i;

    if (!pwSetFavBox)
        return;
    kids = gtk_container_get_children(GTK_CONTAINER(pwSetFavBox));
    for (l = kids; l; l = l->next)
        gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(kids);
    for (i = 0; i < nSetFav; i++)
        gtk_flow_box_insert(GTK_FLOW_BOX(pwSetFavBox), SettingsDesignCard(anSetFav[i], 118), -1);
    gtk_widget_show_all(pwSetFavBox);
    SettingsMarkDesigns();
}

static void
SettingsMarkStars(void)
{
    int i, j;

    fSetBusy = TRUE;
    for (i = 0; i < MAX_SET_DESIGNS; i++)
        if (apwSetStar[i]) {
            gboolean f = FALSE;

            for (j = 0; j < nSetFav; j++)
                if (anSetFav[j] == i)
                    f = TRUE;
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwSetStar[i]), f);
            gtk_button_set_label(GTK_BUTTON(apwSetStar[i]), f ? "\xE2\x98\x85" : "\xE2\x98\x86");
        }
    fSetBusy = FALSE;
}

/* the favourites from the saved setting; fills up with the first designs when fewer than four are known */
static void
SettingsDesignsLoad(void)
{
    /* nothing saved yet (or only the first draft's default): the default favourites */
    const char *szSaved = (*szGUIFavouriteBoards && strcmp(szGUIFavouriteBoards, "Shark Blue|Burgundy Sand|Classic Oak|Deep Sea"))
        ? szGUIFavouriteBoards : "Amber Dusk|Shark Blue|Green Felt|Night";
    gchar **tokens = g_strsplit(szSaved, "|", -1);
    int i, j, n = GTKBoardDesignCount();

    nSetFav = 0;
    for (i = 0; tokens[i] && nSetFav < 4; i++) {
        int idx = GTKBoardDesignFind(g_strstrip(tokens[i]));

        if (idx < 0)
            continue;
        for (j = 0; j < nSetFav; j++)
            if (anSetFav[j] == idx)
                idx = -1;
        if (idx >= 0)
            anSetFav[nSetFav++] = idx;
    }
    g_strfreev(tokens);
    for (i = 0; i < n && nSetFav < 4; i++) {
        gboolean f = FALSE;

        for (j = 0; j < nSetFav; j++)
            if (anSetFav[j] == i)
                f = TRUE;
        if (!f)
            anSetFav[nSetFav++] = i;
    }
    nSetDesign = GTKBoardDesignCurrent();
    SettingsRebuildFavourites();
    SettingsMarkStars();
}

static char *
SettingsFavString(void)
{
    GString *gs = g_string_new(NULL);
    int i;

    for (i = 0; i < nSetFav; i++) {
        if (i)
            g_string_append_c(gs, '|');
        g_string_append(gs, GTKBoardDesignTitle(anSetFav[i]));
    }
    return g_string_free(gs, FALSE);
}

static void
SettingsStarToggled(GtkToggleButton * tb, gpointer data)
{
    int idx = GPOINTER_TO_INT(data), j;

    if (fSetBusy)
        return;
    if (gtk_toggle_button_get_active(tb)) {
        for (j = 0; j < nSetFav; j++)
            if (anSetFav[j] == idx)
                return;
        if (nSetFav == 4) {     /* the oldest favourite makes room */
            for (j = 1; j < 4; j++)
                anSetFav[j - 1] = anSetFav[j];
            nSetFav = 3;
        }
        anSetFav[nSetFav++] = idx;
    } else if (nSetFav > 1) {
        for (j = 0; j < nSetFav; j++)
            if (anSetFav[j] == idx) {
                for (; j + 1 < nSetFav; j++)
                    anSetFav[j] = anSetFav[j + 1];
                nSetFav--;
                break;
            }
    }
    SettingsRebuildFavourites();
    SettingsMarkStars();
}

static void
SettingsOpenMoreClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    gtk_stack_set_visible_child_name(GTK_STACK(pwSettingsStack), "moredesigns");
}

static void
SettingsBackToAppearanceClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    gtk_stack_set_visible_child_name(GTK_STACK(pwSettingsStack), "appearance");
}

static void
SettingsOldAppearanceClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    BoardPreferences(pwBoard);  /* the old Board appearance window (colours, textures) */
}

/* the pictures of all designs are drawn when the page is opened for the first time */
static void
SettingsMoreMapped(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    int i, n = GTKBoardDesignCount();

    if (fSetMoreFilled || !pwSetMoreBox || !pwSetSharkBox)
        return;
    fSetMoreFilled = TRUE;
    for (i = 0; i < n && i < MAX_SET_DESIGNS; i++) {
        GtkWidget *cell = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gboolean fShark = GTKBoardDesignIsShark(i);

        gtk_box_pack_start(GTK_BOX(cell), SettingsDesignCard(i, 118), FALSE, FALSE, 0);
        apwSetStar[i] = gtk_toggle_button_new_with_label("\xE2\x98\x86");   /* every board can be a favourite */
        gtk_style_context_add_class(gtk_widget_get_style_context(apwSetStar[i]), "gnubg-set-star");
        gtk_widget_set_tooltip_text(apwSetStar[i], _("Favourite: shown on the Appearance page"));
        g_signal_connect(apwSetStar[i], "toggled", G_CALLBACK(SettingsStarToggled), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(cell), apwSetStar[i], FALSE, FALSE, 0);
        gtk_flow_box_insert(GTK_FLOW_BOX(fShark ? pwSetSharkBox : pwSetMoreBox), cell, -1);
    }
    gtk_widget_show_all(pwSetSharkBox);
    gtk_widget_show_all(pwSetMoreBox);
    SettingsMarkStars();
    SettingsMarkDesigns();
}

static GtkWidget *
SettingsPageAppearance(void)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *w;
    static const char *const aszPips[N_GUI_SHOW_PIPS - 1] = { N_("Off"), N_("Pips"), N_("EPC") };
    int i;

    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("BOARD DESIGN")), FALSE, FALSE, 0);
    pwSetFavBox = gtk_flow_box_new();
    gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(pwSetFavBox), GTK_SELECTION_NONE);
    gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(pwSetFavBox), 4);
    gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(pwSetFavBox), 2);
    gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(pwSetFavBox), TRUE);
    gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(pwSetFavBox), 8);
    gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(pwSetFavBox), 8);
    gtk_box_pack_start(GTK_BOX(page), pwSetFavBox, FALSE, FALSE, 6);
    w = gtk_button_new_with_label(_("Open..."));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsOpenMoreClicked), NULL);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("More designs"), _("All boards, colours and textures."), w), FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("PIP COUNTS"), "02-match-screen.html#pips"), FALSE, FALSE, 0);
    pwSetPips = gtk_combo_box_text_new();
    for (i = 0; i < (int) N_GUI_SHOW_PIPS - 1; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwSetPips), gettext(aszPips[i]));
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Show pips"), _("Also a quick switch in the left menu."), pwSetPips), FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("WINDOW")), FALSE, FALSE, 0);
    pwSetFull = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(pwSetFull), fFullScreen != 0);
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Full screen"), _("Press F11 or Esc to leave full screen."), pwSetFull),
                       FALSE, FALSE, 0);

    SettingsLoad();
    return page;
}

/* the "More designs" page: not in the list on the left, it opens from the Appearance page */
static GtkWidget *
SettingsPageMoreDesigns(void)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *w, *nb, *box;
    int i;

    w = gtk_button_new_with_label(_("< Back to Appearance"));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    gtk_widget_set_halign(w, GTK_ALIGN_START);
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsBackToAppearanceClicked), NULL);
    gtk_box_pack_start(GTK_BOX(page), w, FALSE, FALSE, 8);
    w = gtk_label_new(_("More designs"));
    gtk_widget_set_halign(w, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-pagetitle");
    gtk_box_pack_start(GTK_BOX(page), w, FALSE, FALSE, 0);
    w = gtk_label_new(_("Click a board to use it. The star puts it among the four favourites of the Appearance page."));
    gtk_widget_set_halign(w, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-explain");
    gtk_box_pack_start(GTK_BOX(page), w, FALSE, FALSE, 0);

    nb = gtk_notebook_new();
    /* boards */
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(box), SettingsSection(_("SHARK BOARDS")), FALSE, FALSE, 0);
    pwSetSharkBox = gtk_flow_box_new();
    pwSetMoreBox = gtk_flow_box_new();
    for (i = 0; i < 2; i++) {
        GtkWidget *fb = i ? pwSetMoreBox : pwSetSharkBox;

        gtk_flow_box_set_selection_mode(GTK_FLOW_BOX(fb), GTK_SELECTION_NONE);
        gtk_flow_box_set_max_children_per_line(GTK_FLOW_BOX(fb), 4);
        gtk_flow_box_set_min_children_per_line(GTK_FLOW_BOX(fb), 2);
        gtk_flow_box_set_homogeneous(GTK_FLOW_BOX(fb), TRUE);
        gtk_flow_box_set_column_spacing(GTK_FLOW_BOX(fb), 8);
        gtk_flow_box_set_row_spacing(GTK_FLOW_BOX(fb), 8);
    }
    gtk_box_pack_start(GTK_BOX(box), pwSetSharkBox, FALSE, FALSE, 6);
    gtk_box_pack_start(GTK_BOX(box), SettingsSection(_("GNU BOARDS")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), pwSetMoreBox, FALSE, FALSE, 6);
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), box, gtk_label_new(_("Boards")));
    g_signal_connect(page, "map", G_CALLBACK(SettingsMoreMapped), NULL);
    /* only one page is left (the 3D view tab was removed: this build has no 3D board), so no tab row */
    gtk_notebook_set_show_tabs(GTK_NOTEBOOK(nb), FALSE);
    gtk_box_pack_start(GTK_BOX(page), nb, FALSE, FALSE, 8);
    return page;
}

/* ---- Advanced page: cards that open the settings windows of one area ---- */

/* ---- the small tables of the Advanced page: one list of rows (switch / number / button), applied with the same
 * "set ..." commands as the old Options window, only for the values that changed ---- */

enum { MI_SWITCH, MI_SPIN_I, MI_SPIN_U, MI_BUTTON };

typedef struct {
    const char *title;
    const char *explain;
    int kind;
    const void *pvar;           /* the int / unsigned variable that holds the setting (or NULL when get is used) */
    int (*get)(void);           /* value of a setting that is not a plain variable */
    const char *cmd;            /* "set ... %s" (switch: on / off) or "set ... %d" (number) */
    int lo, hi;                 /* range of a number */
    GCallback cb;               /* MI_BUTTON: what the button does */
    const char *button;         /* MI_BUTTON: its label */
} MiniItem;

#define MI_SW(t, e, var, cmd) { t, e, MI_SWITCH, &(var), NULL, cmd, 0, 0, NULL, NULL }
#define MI_SWG(t, e, fn, cmd) { t, e, MI_SWITCH, NULL, fn, cmd, 0, 0, NULL, NULL }
#define MI_SPI(t, e, var, cmd, lo, hi) { t, e, MI_SPIN_I, &(var), NULL, cmd, lo, hi, NULL, NULL }
#define MI_SPU(t, e, var, cmd, lo, hi) { t, e, MI_SPIN_U, &(var), NULL, cmd, lo, hi, NULL, NULL }
#define MI_BTN(t, e, label, fn) { t, e, MI_BUTTON, NULL, NULL, NULL, 0, 0, fn, label }

typedef struct {
    const MiniItem *items;
    int n;
    GtkWidget *apw[16];
} MiniTable;

static int
MiniCurrent(const MiniItem * it)
{
    if (it->get)
        return it->get();
    if (it->kind == MI_SPIN_U)
        return (int) *(const unsigned int *) it->pvar;
    return *(const int *) it->pvar;
}

static void
MiniOK(GtkWidget * pw, MiniTable * mt)
{
    char sz[160];
    int i;

    outputoff();
    for (i = 0; i < mt->n; i++) {
        const MiniItem *it = &mt->items[i];

        if (it->kind == MI_SWITCH) {
            int f = gtk_switch_get_active(GTK_SWITCH(mt->apw[i]));

            if (f != (MiniCurrent(it) != 0)) {
                g_snprintf(sz, sizeof sz, it->cmd, f ? "on" : "off");
                UserCommand(sz);
            }
        } else if (it->kind == MI_SPIN_I || it->kind == MI_SPIN_U) {
            int v = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(mt->apw[i]));

            if (v != MiniCurrent(it)) {
                g_snprintf(sz, sizeof sz, it->cmd, v);
                UserCommand(sz);
            }
        }
    }
    UserCommand("save settings");
    outputon();
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
MiniDialog(GtkWidget * parent, const char *title, const MiniItem * items, int n)
{
    MiniTable mt;
    GtkWidget *pwDialog, *box;
    int i;

    g_assert(n <= 16);
    mt.items = items;
    mt.n = n;
    memset(mt.apw, 0, sizeof mt.apw);
    pwDialog = GTKCreateDialog(gettext(title), DT_QUESTION, parent, DIALOG_FLAG_MODAL, G_CALLBACK(MiniOK), &mt);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    gtk_widget_set_size_request(box, 540, -1);
    for (i = 0; i < n; i++) {
        const MiniItem *it = &items[i];
        GtkWidget *w;

        if (it->kind == MI_SWITCH) {
            w = gtk_switch_new();
            gtk_switch_set_active(GTK_SWITCH(w), MiniCurrent(it) != 0);
        } else if (it->kind == MI_BUTTON) {
            w = gtk_button_new_with_label(gettext(it->button));
            gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
            g_signal_connect(w, "clicked", it->cb, NULL);
        } else {
            w = gtk_spin_button_new_with_range(it->lo, it->hi, 1);
            gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(w), TRUE);
            gtk_spin_button_set_value(GTK_SPIN_BUTTON(w), MiniCurrent(it));
        }
        mt.apw[i] = w;
        gtk_box_pack_start(GTK_BOX(box), SettingsRow(gettext(it->title), it->explain ? gettext(it->explain) : NULL, w),
                           FALSE, FALSE, 0);
    }
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), box);
    GTKRunDialog(pwDialog);
}

static int
MiniEndGameWarning(void)
{
    return GetWarningEnabled(WARN_ENDGAME);
}

static int
MiniDiceArea(void)
{
    BoardData *bd = BOARD(pwBoard)->board_data;

    return bd->rd->fDiceArea;
}

/* Game flow: how a game runs by itself, what it asks, what the tutor looks at */
static void
SettingsAdvGameFlow(GtkWidget * pw, gpointer UNUSED(p))
{
    static const MiniItem items[] = {
        MI_SW(N_("Start new games immediately"), N_("When a game is over, the next one of the match starts by itself."),
              fAutoGame, "set automatic game %s"),
        MI_SW(N_("Roll the dice automatically"),
              N_("On your turn, when you may not double, the dice roll by themselves."),
              fAutoRoll, "set automatic roll %s"),
        MI_SW(N_("Play forced moves automatically"),
              N_("When you have no legal move or only one, the program plays it for you."),
              fAutoMove, "set automatic move %s"),
        MI_SW(N_("Play bearoff moves automatically"),
              N_("In a bearoff without contact, a clear move that takes off the most checkers is played for you."),
              fAutoBearoff, "set automatic bearoff %s"),
        MI_SWG(N_("Ask before ending a game"), N_("Asks you first when you press the End game button."),
               MiniEndGameWarning, "set warning endgame %s"),
        MI_SW(N_("Ask before aborting a game"),
              N_("Asks you first when ending a game or starting a new one would erase the game in progress."),
              fConfirmNew, "set confirm new %s"),
        MI_SW(N_("Go to the first game of an opened match"),
              N_("A match you open shows its first move, not its last."), fGotoFirstGame, "set gotofirstgame %s"),
        MI_SW(N_("Tutor checks cube decisions"), N_("Only matters when the Tutor is on (Settings > Game)."),
              fTutorCube, "set tutor cube %s"),
        MI_SW(N_("Tutor checks checker play"), N_("Only matters when the Tutor is on (Settings > Game)."),
              fTutorChequer, "set tutor chequer %s"),
        MI_SPU(N_("Default match length"), N_("The length of a new match when none is chosen. 0 = money game."),
               nDefaultLength, "set matchlength %d", 0, 99),
    };

    MiniDialog(pw, N_("Game flow"), items, (int) G_N_ELEMENTS(items));
}

/* Display: small things about how moves are shown */
static void
SettingsAdvDisplay(GtkWidget * pw, gpointer UNUSED(p))
{
    static const MiniItem items[] = {
        MI_SW(N_("Clockwise movement"), N_("Turns the board around so the second player's checkers move clockwise."),
              fClockwise, "set clockwise %s"),
        MI_SPU(N_("Move delay (ms)"), N_("A pause after each computer move so you can follow it."), nDelay,
               "set delay %d", 0, 3000),
        MI_SW(N_("Show computer moves"),
              N_("Shows every move a computer player makes. Turn it off to speed up matches between computers."),
              fDisplay, "set display %s"),
        MI_SW(N_("Higher die on the left"), N_("The two dice are always shown with the higher one on the left."),
              fGUIHighDieFirst, "set gui highdiefirst %s"),
        MI_SW(N_("Show target points while dragging"),
              N_("Colours the points a checker can go to as soon as you start dragging it."),
              fGUIDragTargetHelp, "set gui dragtargethelp %s"),
        MI_SWG(N_("Show dice below the board"),
               N_("On your turn to roll, dice appear below the board and you can click them to roll."),
               MiniDiceArea, "set gui dicearea %s"),
        MI_BTN(N_("SmartSit"), N_("Opened matches turn so that you sit at the bottom. Edit the names that are you."),
               N_("Edit names..."), G_CALLBACK(GTKCommandEditKeyNames)),
    };

    MiniDialog(pw, N_("Display"), items, (int) G_N_ELEMENTS(items));
}

/* Files and saving */
static void
SettingsAdvFiles(GtkWidget * pw, gpointer UNUSED(p))
{
    static const MiniItem items[] = {
        MI_SPI(N_("Auto save every (minutes)"),
               N_("How often a running analysis or rollout is saved. Also switch on the two lines below."),
               nAutoSaveTime, "set autosave time %d", 1, 240),
        MI_SW(N_("Auto save analysis"), N_("Saves during and after the analysis of games and matches."),
              fAutoSaveAnalysis, "set autosave analysis %s"),
        MI_SW(N_("Auto save rollouts"), N_("Saves during and after rollouts."), fAutoSaveRollout,
              "set autosave rollout %s"),
        MI_SW(N_("Ask before deleting auto saves"), N_("Asks you first when the automatic saves are deleted."),
              fAutoSaveConfirmDelete, "set autosave confirm %s"),
        MI_SW(N_("Ask before overwriting files"), N_("Asks you first when a save would replace an existing file."),
              fConfirmSave, "set confirm save %s"),
    };

    MiniDialog(pw, N_("Files and saving"), items, (int) G_N_ELEMENTS(items));
}

/* Rules and cube */
static void
SettingsAdvRules(GtkWidget * pw, gpointer UNUSED(p))
{
    static const MiniItem items[] = {
        MI_SW(N_("Use the doubling cube"), N_("Players may offer to raise the stakes with the cube."), fCubeUse,
              "set cube use %s"),
        MI_SW(N_("Use the Crawford rule"),
              N_("In a match, the cube is not used in the game after a player reaches match point."),
              fAutoCrawford, "set automatic crawford %s"),
        MI_SW(N_("Use the Jacoby rule"),
              N_("Gammons and backgammons count only after the cube was turned. Money games only."), fJacoby,
              "set jacoby %s"),
        MI_SPU(N_("Beavers (most)"), N_("How many instant redoubles are allowed. Money games only."), nBeavers,
               "set beavers %d", 0, 12),
        MI_SPU(N_("Automatic doubles (most)"),
               N_("How often the cube turns by itself after an opening double. Money games only."), cAutoDoubles,
               "set automatic doubles %d", 0, 12),
    };

    MiniDialog(pw, N_("Rules and cube"), items, (int) G_N_ELEMENTS(items));
}

/* Animation: how automatically moved checkers are shown */
typedef struct {
    GtkWidget *combo, *scale;
} AnimWidgets;

static void
SettingsAnimOK(GtkWidget * pw, AnimWidgets * aw)
{
    char sz[64];
    int n = gtk_combo_box_get_active(GTK_COMBO_BOX(aw->combo));
    unsigned int u = (unsigned int) gtk_range_get_value(GTK_RANGE(aw->scale));

    outputoff();
    if (n == 0 && animGUI != ANIMATE_NONE)
        UserCommand("set gui animation none");
    else if (n == 1 && animGUI != ANIMATE_BLINK)
        UserCommand("set gui animation blink");
    else if (n == 2 && animGUI != ANIMATE_SLIDE)
        UserCommand("set gui animation slide");
    if (u != nGUIAnimSpeed) {
        sprintf(sz, "set gui animation speed %u", u);
        UserCommand(sz);
    }
    UserCommand("save settings");
    outputon();
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
SettingsAnimComboChanged(GtkComboBox * combo, gpointer scale)
{
    gtk_widget_set_sensitive(GTK_WIDGET(scale), gtk_combo_box_get_active(combo) != 0);
}

static void
SettingsAdvAnimation(GtkWidget * pw, gpointer UNUSED(p))
{
    AnimWidgets aw;
    GtkWidget *pwDialog, *box, *speed;

    pwDialog = GTKCreateDialog(_("Animation"), DT_QUESTION, pw, DIALOG_FLAG_MODAL, G_CALLBACK(SettingsAnimOK), &aw);
    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_set_border_width(GTK_CONTAINER(box), 8);
    gtk_widget_set_size_request(box, 540, -1);

    aw.combo = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(aw.combo), _("None"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(aw.combo), _("Blink"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(aw.combo), _("Slide"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(aw.combo), animGUI == ANIMATE_BLINK ? 1 : animGUI == ANIMATE_SLIDE ? 2 : 0);
    gtk_box_pack_start(GTK_BOX(box),
                       SettingsRow(_("Moving checkers"),
                                   _("How checkers that the program moves for you (computer, forced and automatic "
                                     "moves) are shown: not at all, blinking between the points, or sliding."),
                                   aw.combo), FALSE, FALSE, 0);

    aw.scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 7, 1);
    gtk_scale_set_draw_value(GTK_SCALE(aw.scale), FALSE);
    gtk_scale_set_digits(GTK_SCALE(aw.scale), 0);
    gtk_range_set_value(GTK_RANGE(aw.scale), nGUIAnimSpeed);
    gtk_widget_set_size_request(aw.scale, 160, -1);
    speed = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(speed), gtk_label_new(_("Slow")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(speed), aw.scale, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(speed), gtk_label_new(_("Fast")), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), SettingsRow(_("Speed"), _("How fast the checkers move."), speed), FALSE, FALSE, 0);
    g_signal_connect(aw.combo, "changed", G_CALLBACK(SettingsAnimComboChanged), aw.scale);
    gtk_widget_set_sensitive(aw.scale, gtk_combo_box_get_active(GTK_COMBO_BOX(aw.combo)) != 0);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), box);
    GTKRunDialog(pwDialog);
}

/* Sound effects: one sound for each event (the page of the old Sound tab, without the switch that General has
 * and without the "sound command") */
static void
SettingsSoundOK(GtkWidget * pw, gpointer UNUSED(p))
{
    SetSoundSettings();
    outputoff();
    UserCommand("save settings");
    outputon();
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
SettingsAdvSound(GtkWidget * pw, gpointer UNUSED(p))
{
    optionswidget ow;
    GtkWidget *pwDialog, *page;

    memset(&ow, 0, sizeof ow);
    ow.pwNoteBook = gtk_notebook_new();
    append_sound_options(&ow);  /* builds the old Sound page into a notebook that we then take apart */
    page = gtk_notebook_get_nth_page(GTK_NOTEBOOK(ow.pwNoteBook), 0);
    g_object_ref(page);
    gtk_notebook_remove_page(GTK_NOTEBOOK(ow.pwNoteBook), 0);
    gtk_widget_destroy(ow.pwNoteBook);

    /* "Enable sound effects" is the Sound switch of General, the sound command is for developers */
    gtk_widget_set_no_show_all(soundsEnabled, TRUE);
    gtk_widget_hide(soundsEnabled);
    gtk_widget_set_no_show_all(gtk_widget_get_parent(pwSoundCommand), TRUE);
    gtk_widget_hide(gtk_widget_get_parent(pwSoundCommand));
    /* SHARK is silent when it opens and when it closes (a decision), so those two events say so */
    {
        GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(soundList));
        GtkTreeIter iter;
        int i;

        for (i = 0; i < 2 && gtk_tree_model_iter_nth_child(model, &iter, NULL, i); i++) {
            char *txt = g_strdup(i ? _("Exiting SHARK (always silent)") : _("Starting SHARK (always silent)"));

            gtk_list_store_set(GTK_LIST_STORE(model), &iter, 0, txt, -1);
            g_free(txt);
        }
    }
    /* the sounds of the events can be edited whether the sound is on or off */
    gtk_widget_set_sensitive(soundFrame, TRUE);
    gtk_widget_set_sensitive(soundList, TRUE);
    gtk_widget_set_sensitive(soundEnabled, TRUE);
    gtk_widget_set_sensitive(soundPath, TRUE);
    gtk_widget_set_sensitive(soundPathButton, TRUE);
    gtk_widget_set_sensitive(soundPlayButton, TRUE);
    gtk_widget_set_sensitive(soundDefaultButton, TRUE);

    pwDialog = GTKCreateDialog(_("Sound effects"), DT_QUESTION, pw, DIALOG_FLAG_MODAL, G_CALLBACK(SettingsSoundOK), NULL);
    gtk_widget_set_size_request(page, 560, 440);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), page);
    g_object_unref(page);
    GTKRunDialog(pwDialog);
}

/* Database: the page of the old Database tab */
static void
SettingsDatabaseOK(GtkWidget * pw, gpointer UNUSED(p))
{
    RelationalSaveOptions();
    outputoff();
    UserCommand("save settings");
    outputon();
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
SettingsAdvDatabase(GtkWidget * pw, gpointer UNUSED(p))
{
    GtkWidget *pwDialog, *page;

    pwDialog = GTKCreateDialog(_("Database"), DT_QUESTION, pw, DIALOG_FLAG_MODAL, G_CALLBACK(SettingsDatabaseOK), NULL);
    page = RelationalOptions();
    gtk_container_set_border_width(GTK_CONTAINER(page), 4);
    gtk_widget_set_size_request(page, 560, -1);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), page);
    RelationalOptionsShown();
    GTKRunDialog(pwDialog);
}

/* Developer: every old setting, in the old window (only when developer mode is on) */
static void
SettingsAdvDeveloper(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKSetOptionsPage(NULL);
}

static void
SettingsAdvPlayers(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKPlayersDialog();
}

static void
SettingsAdvExport(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    UserCommand("show export");
}

static void
SettingsAdvShortcuts(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKShortcutsDialog();
}

static void
SettingsPanelItemActivate(GtkMenuItem * UNUSED(item), gpointer data)
{
    GTKPanelToggle((const char *) data);
}

/* Panels: a small list with a tick for every panel window that is open */
static void
SettingsAdvPanels(GtkWidget * pw, gpointer UNUSED(p))
{
    static const struct {
        const char *label;
        const char *action;
    } panels[] = {
        { N_("Commentary"), "PanelCommentaryAction" },
        { N_("Theory"), "PanelTheoryAction" },
        { N_("Command"), "PanelCommandAction" },
        { N_("Message"), "PanelMessageAction" },
    };
    GtkWidget *menu = gtk_menu_new();
    size_t i;

    for (i = 0; i < G_N_ELEMENTS(panels); i++) {
        GtkWidget *item = gtk_check_menu_item_new_with_label(gettext(panels[i].label));

        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), GTKPanelActive(panels[i].action));
        g_signal_connect(item, "activate", G_CALLBACK(SettingsPanelItemActivate), (gpointer) panels[i].action);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    }
    gtk_widget_show_all(menu);
    gtk_menu_popup_at_widget(GTK_MENU(menu), pw, GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, NULL);
}

static GtkWidget *
SettingsAdvCard(const char *title, const char *sub, GCallback cb)
{
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *l = gtk_label_new(title), *btn;

    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-cardtitle");
    gtk_box_pack_start(GTK_BOX(left), l, FALSE, FALSE, 0);
    l = gtk_label_new(sub);
    gtk_label_set_xalign(GTK_LABEL(l), 0);
    gtk_label_set_line_wrap(GTK_LABEL(l), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(l), 26);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-explain");
    gtk_box_pack_start(GTK_BOX(left), l, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(card), left, TRUE, TRUE, 0);
    btn = gtk_button_new_with_label(_("Open"));
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-set-button");
    gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);
    g_signal_connect(btn, "clicked", cb, NULL);
    gtk_box_pack_end(GTK_BOX(card), btn, FALSE, FALSE, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(card), "gnubg-set-card");
    return card;
}

typedef struct {
    const char *title;
    const char *sub;
    GCallback cb;
} AdvCard;

/* a heading and two columns of cards */
static void
SettingsAdvGroup(GtkWidget * page, const char *heading, const AdvCard * cards, size_t n)
{
    GtkWidget *grid = gtk_grid_new();
    size_t i;

    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 12);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    for (i = 0; i < n; i++)
        gtk_grid_attach(GTK_GRID(grid), SettingsAdvCard(gettext(cards[i].title), gettext(cards[i].sub), cards[i].cb),
                        (int) (i % 2), (int) (i / 2), 1, 1);
    gtk_box_pack_start(GTK_BOX(page), SettingsSection(gettext(heading)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), grid, FALSE, FALSE, 4);
}

/* Speed test: the old "Evaluation speed" window (Calibrate button) */
static void
SettingsAdvSpeed(GtkWidget * pw, gpointer UNUSED(p))
{
    GTKSetCurrentParent(pw);    /* the Settings window is modal: the speed window must be a child of it */
    GTKShowCalibration();
}

static GtkWidget *
SettingsPageAdvanced(void)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    static const AdvCard playing[] = {
        { N_("Game flow"), N_("Auto roll, forced moves, questions, tutor"), G_CALLBACK(SettingsAdvGameFlow) },
        { N_("Rules and cube"), N_("Cube, Crawford, Jacoby, beavers"), G_CALLBACK(SettingsAdvRules) },
        { N_("Display"), N_("Clockwise, delay, dice, SmartSit"), G_CALLBACK(SettingsAdvDisplay) },
        { N_("Animation"), N_("Speed of moving checkers"), G_CALLBACK(SettingsAdvAnimation) },
        { N_("Players"), N_("Computer players and their levels"), G_CALLBACK(SettingsAdvPlayers) },
    };
    static const AdvCard look[] = {
        { N_("Advanced board settings"), N_("Colours, checkers, dice, light, designs"),
         G_CALLBACK(SettingsOldAppearanceClicked) },
        { N_("Panels"), N_("Commentary, theory, command"), G_CALLBACK(SettingsAdvPanels) },
    };
    static const AdvCard data[] = {
        { N_("Export"), N_("HTML, text and picture export"), G_CALLBACK(SettingsAdvExport) },
        { N_("Database"), N_("Relational database of matches"), G_CALLBACK(SettingsAdvDatabase) },
        { N_("Speed test"), N_("How fast this computer evaluates positions"), G_CALLBACK(SettingsAdvSpeed) },
    };
    static const AdvCard system[] = {
        { N_("Files and saving"), N_("Auto save, overwrite question"), G_CALLBACK(SettingsAdvFiles) },
        { N_("Sound effects"), N_("A sound for each event"), G_CALLBACK(SettingsAdvSound) },
        { N_("Shortcuts"), N_("The keys that work today (view only)"), G_CALLBACK(SettingsAdvShortcuts) },
        { N_("Developer"), N_("All old settings in the old window"), G_CALLBACK(SettingsAdvDeveloper) },
    };

    SettingsAdvGroup(page, N_("PLAYING"), playing, G_N_ELEMENTS(playing));
    SettingsAdvGroup(page, N_("LOOK"), look, G_N_ELEMENTS(look));
    SettingsAdvGroup(page, N_("ANALYSIS AND DATA"), data, G_N_ELEMENTS(data));
    /* the last card (Developer) only when developer mode is on (Ctrl+Shift+F11, "set gui developer on") */
    SettingsAdvGroup(page, N_("SYSTEM"), system, G_N_ELEMENTS(system) - (fGUIDeveloper ? 0 : 1));
    return page;
}

/* ---- Analysis page ---- */

static void
SettingsLevelChanged(GtkComboBox * combo, gpointer UNUSED(p))
{
    const char *txt = GTKAnalysisLevelText(gtk_combo_box_get_active(combo));

    gtk_label_set_text(GTK_LABEL(pwSetLevelText), txt ? txt : "");
}

static void
SettingsAnalysisAdvancedClicked(GtkWidget * pw, gpointer UNUSED(p))
{
    int row;
    const char *txt;

    /* a level chosen in the list but not applied yet is applied first, so the table shows it */
    outputoff();
    GTKAnalysisLevelApply(pwSetLevel);
    outputon();
    GTKAnalysisAdvanced(pw);    /* only the table of checker play and cube decisions */
    row = GTKAnalysisLevelLoad(pwSetLevel);     /* the table may have made it a different level */
    txt = GTKAnalysisLevelText(row);
    gtk_label_set_text(GTK_LABEL(pwSetLevelText), txt ? txt : "");
}

static void
SettingsRolloutAdvancedClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    SetRollouts(NULL, 0, NULL);
}

static GtkWidget *
SettingsSpin(double lo, double hi, double step, int digits)
{
    GtkWidget *w = gtk_spin_button_new_with_range(lo, hi, step);

    gtk_spin_button_set_digits(GTK_SPIN_BUTTON(w), digits);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(w), TRUE);
    return w;
}

static GtkWidget *
SettingsPageAnalysis(void)
{
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *box, *w;
    static const char *const aszMistake[3] = { N_("Minor mistake from"), N_("Mistake from"), N_("Blunder from") };
    static const char *const aszShown[4] = { N_("3"), N_("5"), N_("10"), N_("All") };
    int i;

    /* level */
    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("LEVEL"), "05-analysis.html#levels"), FALSE, FALSE, 0);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    pwSetLevel = GTKAnalysisLevelCombo();
    gtk_box_pack_start(GTK_BOX(box), pwSetLevel, FALSE, FALSE, 0);
    w = gtk_button_new_with_label(_("Advanced..."));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsAnalysisAdvancedClicked), NULL);
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), SettingsRow(_("Analysis level"), NULL, box), FALSE, FALSE, 0);
    pwSetLevelText = gtk_label_new("");
    gtk_widget_set_halign(pwSetLevelText, GTK_ALIGN_START);
    gtk_label_set_xalign(GTK_LABEL(pwSetLevelText), 0);
    gtk_label_set_line_wrap(GTK_LABEL(pwSetLevelText), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(pwSetLevelText), 80);
    gtk_style_context_add_class(gtk_widget_get_style_context(pwSetLevelText), "gnubg-set-explain");
    gtk_box_pack_start(GTK_BOX(page), pwSetLevelText, FALSE, FALSE, 6);
    g_signal_connect(pwSetLevel, "changed", G_CALLBACK(SettingsLevelChanged), NULL);

    /* rollout */
    gtk_box_pack_start(GTK_BOX(page), SettingsSection(_("ROLLOUT")), FALSE, FALSE, 0);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(box), gtk_label_new(_("Trials:")), FALSE, FALSE, 0);
    pwSetTrials = SettingsSpin(1, 36 * 1296 * 1296, 36, 0);
    gtk_box_pack_start(GTK_BOX(box), pwSetTrials, FALSE, FALSE, 0);
    w = gtk_button_new_with_label(_("Advanced..."));
    gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-button");
    g_signal_connect(w, "clicked", G_CALLBACK(SettingsRolloutAdvancedClicked), NULL);
    gtk_box_pack_start(GTK_BOX(box), w, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(page), SettingsRow(_("Rollout"), NULL, box), FALSE, FALSE, 0);

    /* analysis card */
    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("ANALYSIS CARD"), "05-analysis.html#card"), FALSE, FALSE, 0);
    pwSetMovesShown = gtk_combo_box_text_new();
    for (i = 0; i < 4; i++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwSetMovesShown), gettext(aszShown[i]));
    gtk_box_pack_start(GTK_BOX(page),
                       SettingsRow(_("Moves shown in the analysis card"),
                                   _("The move you played is always shown as well."), pwSetMovesShown), FALSE, FALSE, 0);

    /* mistake thresholds */
    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("MISTAKE THRESHOLDS (EQUITY LOSS)"), "07-move-marks.html#limits"), FALSE, FALSE, 0);
    for (i = 0; i < 3; i++) {
        apwSetSkill[i] = SettingsSpin(0, 1, 0.01, 3);
        gtk_box_pack_start(GTK_BOX(page), SettingsRow(gettext(aszMistake[i]), NULL, apwSetSkill[i]), FALSE, FALSE, 0);
    }

    /* luck thresholds: lucky and unlucky share one box */
    gtk_box_pack_start(GTK_BOX(page), SettingsSectionHelp(_("LUCK THRESHOLDS"), "07-move-marks.html#luck"), FALSE, FALSE, 0);
    apwSetLuck[0] = SettingsSpin(0, 1, 0.01, 2);
    gtk_box_pack_start(GTK_BOX(page), SettingsRow(_("Lucky / unlucky from"), NULL, apwSetLuck[0]), FALSE, FALSE, 0);
    apwSetLuck[1] = SettingsSpin(0, 1, 0.01, 2);
    gtk_box_pack_start(GTK_BOX(page), SettingsRow(_("Very lucky / very unlucky from"), NULL, apwSetLuck[1]),
                       FALSE, FALSE, 0);

    SettingsLoad();
    return page;
}

static GtkWidget *
SettingsPagePlaceholder(void)
{
    GtkWidget *l = gtk_label_new(_("This page is not ready yet. Use the old Settings window for now."));

    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-explain");
    return l;
}

static GtkWidget *pwSettingsNavMain = NULL, *pwSettingsNavAdv = NULL;

/* The list has two parts: the four main pages, and Advanced alone at the bottom.  data = index of the first
 * page of the list.  Only the list of the page shown is drawn as selected. */
static void
SettingsNavSelected(GtkListBox * box, GtkListBoxRow * row, gpointer data)
{
    GtkStyleContext *sc;

    if (!row || !pwSettingsStack)
        return;
    gtk_stack_set_visible_child_name(GTK_STACK(pwSettingsStack),
                                     settingsPages[GPOINTER_TO_INT(data) + gtk_list_box_row_get_index(row)].name);
    sc = gtk_widget_get_style_context(GTK_WIDGET(box));
    gtk_style_context_remove_class(sc, "gnubg-set-inactive");
    sc = gtk_widget_get_style_context(GTK_WIDGET(box) == pwSettingsNavMain ? pwSettingsNavAdv : pwSettingsNavMain);
    gtk_style_context_add_class(sc, "gnubg-set-inactive");
}

static void
SettingsNavActivated(GtkListBox * box, GtkListBoxRow * row, gpointer data)
{
    SettingsNavSelected(box, row, data);
}

static void
SettingsResetClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    SettingsLoad();
}

static void
SettingsCancelClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    gtk_widget_destroy(pwSettingsWin);
}

static void
SettingsApplyClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    SettingsApply();
    gtk_widget_destroy(pwSettingsWin);
}

static void
SettingsDestroyed(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    pwSettingsWin = pwSettingsStack = pwSetSound = pwSetLangLabel = pwSetFolder = pwSetFull = pwSettingsNavMain = pwSettingsNavAdv = NULL;
    padjSetCache = padjSetThreads = NULL;
    pwSetVariation = pwSetManual = pwSetManip = pwSetHintSame =pwSetHintAdv =pwSetTutor = pwSetTutorSkill = NULL;
    pwSetUndo = NULL;           /* was missing: SettingsLoad() used the dangling pointer the next time (use after free) */
    pwSetDiceNote = pwSetManipButton = NULL;
    apwSetDiceType[0] = apwSetDiceType[1] = apwSetDiceType[2] = NULL;
    pwSetDiceExplain[0] = pwSetDiceExplain[1] = pwSetDiceExplain[2] = NULL;
    pwSetLevel = pwSetLevelText = pwSetTrials = pwSetMovesShown = NULL;
    pwSetFavBox = pwSetPips = pwSetMoreBox = pwSetSharkBox = NULL;
    fSetMoreFilled = FALSE;
    memset(apwSetStar, 0, sizeof apwSetStar);
    nSetDesign = -1;
    apwSetSkill[0] = apwSetSkill[1] = apwSetSkill[2] = apwSetLuck[0] = apwSetLuck[1] = NULL;
}

extern void
GTKSettingsDialog(void)
{
    GtkWidget *outer, *nav, *list, *listAdv, *right, *foot, *btn, *scroll;
    size_t i;

    if (pwSettingsWin) {
        gtk_window_present(GTK_WINDOW(pwSettingsWin));
        return;
    }
    pwSettingsWin = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(pwSettingsWin), _("Settings"));
    gtk_window_set_transient_for(GTK_WINDOW(pwSettingsWin), GTK_WINDOW(pwMain));
    gtk_window_set_modal(GTK_WINDOW(pwSettingsWin), TRUE);
    gtk_window_set_position(GTK_WINDOW(pwSettingsWin), GTK_WIN_POS_CENTER_ON_PARENT);
    gtk_window_set_default_size(GTK_WINDOW(pwSettingsWin), 900, 760);
    g_signal_connect(pwSettingsWin, "destroy", G_CALLBACK(SettingsDestroyed), NULL);

    outer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_container_add(GTK_CONTAINER(pwSettingsWin), outer);

    /* left: the categories */
    nav = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_style_context_add_class(gtk_widget_get_style_context(nav), "gnubg-set-nav");
    gtk_widget_set_size_request(nav, 200, -1);
    {
        GtkWidget *h = gtk_label_new(_("Settings"));

        gtk_widget_set_halign(h, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(h), "gnubg-set-navhead");
        gtk_box_pack_start(GTK_BOX(nav), h, FALSE, FALSE, 0);
    }
    /* the main pages (list) and Advanced at the very bottom (listAdv), under a thin line */
    list = gtk_list_box_new();
    listAdv = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_BROWSE);
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(listAdv), GTK_SELECTION_BROWSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(list), "gnubg-set-mainlist");
    gtk_style_context_add_class(gtk_widget_get_style_context(listAdv), "gnubg-set-advlist");
    gtk_style_context_add_class(gtk_widget_get_style_context(listAdv), "gnubg-set-inactive");
    for (i = 0; i < G_N_ELEMENTS(settingsPages); i++) {
        GtkWidget *l = gtk_label_new(gettext(settingsPages[i].title));

        gtk_widget_set_halign(l, GTK_ALIGN_START);
        gtk_widget_set_valign(l, GTK_ALIGN_CENTER);
        gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-set-navitem");
        gtk_list_box_insert(GTK_LIST_BOX(i < G_N_ELEMENTS(settingsPages) - 1 ? list : listAdv), l, -1);
    }
    pwSettingsNavMain = list;
    pwSettingsNavAdv = listAdv;
    gtk_box_pack_start(GTK_BOX(nav), list, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(nav), listAdv, FALSE, FALSE, 10);
    {
        GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);

        gtk_style_context_add_class(gtk_widget_get_style_context(sep), "gnubg-set-navsep");
        gtk_box_pack_end(GTK_BOX(nav), sep, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(outer), nav, FALSE, FALSE, 0);

    /* right: the pages and the footer */
    right = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(outer), right, TRUE, TRUE, 0);
    pwSettingsStack = gtk_stack_new();
    gtk_stack_set_vhomogeneous(GTK_STACK(pwSettingsStack), FALSE);      /* a short page is not as high as the longest */
    for (i = 0; i < G_N_ELEMENTS(settingsPages); i++) {
        GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
        GtkWidget *h = gtk_label_new(gettext(settingsPages[i].title));
        GtkWidget *lead = gtk_label_new(gettext(settingsPages[i].lead));

        gtk_widget_set_halign(h, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(h), "gnubg-set-pagetitle");
        gtk_widget_set_halign(lead, GTK_ALIGN_START);
        gtk_style_context_add_class(gtk_widget_get_style_context(lead), "gnubg-set-explain");
        gtk_box_pack_start(GTK_BOX(page), h, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(page), lead, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(page),
                           i == 0 ? SettingsPageGeneral() : i == 1 ? SettingsPageAppearance() :
                           i == 2 ? SettingsPageAnalysis() : i == 3 ? SettingsPageGame() :
                           i == 4 ? SettingsPageAdvanced() : SettingsPagePlaceholder(),
                           FALSE, FALSE, 8);
        gtk_widget_set_margin_start(page, 28);
        gtk_widget_set_margin_end(page, 28);
        gtk_widget_set_margin_top(page, 22);
        gtk_stack_add_named(GTK_STACK(pwSettingsStack), page, settingsPages[i].name);
    }
    {
        GtkWidget *more = SettingsPageMoreDesigns();

        gtk_widget_set_margin_start(more, 28);
        gtk_widget_set_margin_end(more, 28);
        gtk_widget_set_margin_top(more, 10);
        gtk_stack_add_named(GTK_STACK(pwSettingsStack), more, "moredesigns");
    }
    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(scroll), pwSettingsStack);
    gtk_box_pack_start(GTK_BOX(right), scroll, TRUE, TRUE, 0);

    foot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(foot), "gnubg-set-foot");
    btn = gtk_button_new_with_label(_("Reset this page"));
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-set-button");
    g_signal_connect(btn, "clicked", G_CALLBACK(SettingsResetClicked), NULL);
    gtk_box_pack_start(GTK_BOX(foot), btn, FALSE, FALSE, 0);
    btn = gtk_button_new_with_label(_("Apply"));
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-set-button");
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-set-main");
    g_signal_connect(btn, "clicked", G_CALLBACK(SettingsApplyClicked), NULL);
    gtk_box_pack_end(GTK_BOX(foot), btn, FALSE, FALSE, 0);
    btn = gtk_button_new_with_label(_("Cancel"));
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-set-button");
    g_signal_connect(btn, "clicked", G_CALLBACK(SettingsCancelClicked), NULL);
    gtk_box_pack_end(GTK_BOX(foot), btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(right), foot, FALSE, FALSE, 0);

    gtk_widget_show_all(pwSettingsWin);
    gtk_list_box_select_row(GTK_LIST_BOX(listAdv), gtk_list_box_get_row_at_index(GTK_LIST_BOX(listAdv), 0));
    gtk_list_box_select_row(GTK_LIST_BOX(list), gtk_list_box_get_row_at_index(GTK_LIST_BOX(list), 0));
    g_signal_connect(list, "row-selected", G_CALLBACK(SettingsNavSelected), GINT_TO_POINTER(0));
    g_signal_connect(list, "row-activated", G_CALLBACK(SettingsNavActivated), GINT_TO_POINTER(0));
    g_signal_connect(listAdv, "row-selected", G_CALLBACK(SettingsNavSelected), GINT_TO_POINTER((int) G_N_ELEMENTS(settingsPages) - 1));
    g_signal_connect(listAdv, "row-activated", G_CALLBACK(SettingsNavActivated), GINT_TO_POINTER((int) G_N_ELEMENTS(settingsPages) - 1));
}
#endif                          /* GTK3 */
