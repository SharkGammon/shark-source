/*
 * Copyright (C) 2000-2003 Gary Wong <gtw@gnu.org>
 * Copyright (C) 2001-2026 the AUTHORS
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
#include "gnubgmodule.h"
#include "gtkuidefs.h"

#include <glib.h>
#include <ctype.h>
#include <glib/gstdio.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <locale.h>

#if defined(HAVE_UNISTD_H)
#include <unistd.h>
#endif
#if defined(HAVE_LIB_READLINE)
#include <readline/history.h>
#include <readline/readline.h>
#endif

#if defined(WIN32)
#include <io.h>
#endif

#include "analysis.h"
#include "backgammon.h"
#include "botpersona.h"
#include "sgf.h"
#include "dice.h"
#include "drawboard.h"
#include "gtkboard.h"
#include "gtkchequer.h"
#include "gtkcube.h"
#include "gtkgame.h"
#include "gtkmet.h"
#include "gtkmovefilter.h"
#include "gtkprefs.h"
#include "gtksplash.h"
#include "gtkrelational.h"
#include "gtkfile.h"
#include "matchequity.h"
#include "openurl.h"
#include "positionid.h"
#include "sound.h"
#include "gtkoptions.h"
#include "gtktoolbar.h"
#include "gtkutil.h"
#include "format.h"
#include "formatgs.h"
#include "renderprefs.h"
#include "credits.h"
#include "matchid.h"
#include "gtkwindows.h"
#include "export.h"
#include "gtkmovelistctrl.h"
#include "rollout.h"
#include "util.h"
#include "sharkbite.h"
#include "reroll.h"
#include "multithread.h"
#include "gtkscoremap.h"
#if defined(USE_BOARD3D)
#include "inc3d.h"
#endif
#include "gnubgstock.h"

#define KEY_ESCAPE -229

#if defined(USE_BOARD3D)
gboolean widget3dValid;
#endif

static void TogglePanel(guint iType, guint iActionID, GtkToggleAction * action,
                        GtkToggleAction * alt, gpointer user_data);

static void ToolbarStyle(guint iType, guint iActionID, GtkRadioAction * action,
                         GtkRadioAction * alt, gpointer user_data);

static char *newLang;

static guint apply_panel_width_idle = 0;

/* Hack this for now to stop re-entering - should be fixed when menu switched to actions */
int inCallback = FALSE;

/* Enumeration to be used as index to the table of command strings below
 * (since GTK will only let us put integers into a GtkItemFactoryEntry,
 * and that might not be big enough to hold a pointer).  Must be kept in
 * sync with the string array aszCommands! */
typedef enum {
    CMD_ACCEPT,
    CMD_ANALYSE_CLEAR_MOVE,
    CMD_ANALYSE_CLEAR_GAME,
    CMD_ANALYSE_CLEAR_MATCH,
    CMD_ANALYSE_MOVE,
    CMD_ANALYSE_GAME,
    CMD_ANALYSE_MATCH,
    CMD_ANALYSE_ROLLOUT_CUBE,
    CMD_ANALYSE_ROLLOUT_MOVE,
    CMD_ANALYSE_ROLLOUT_GAME,
    CMD_ANALYSE_ROLLOUT_MATCH,
    CMD_CLEAR_TURN,
    CMD_CMARK_CUBE_CLEAR,
    CMD_CMARK_CUBE_SHOW,
    CMD_CMARK_MOVE_CLEAR,
    CMD_CMARK_MOVE_SHOW,
    CMD_CMARK_GAME_CLEAR,
    CMD_CMARK_GAME_SHOW,
    CMD_CMARK_MATCH_CLEAR,
    CMD_CMARK_MATCH_SHOW,
    CMD_END_GAME,
    CMD_DECLINE,
    CMD_DOUBLE,
    CMD_EVAL,
    CMD_HELP,
    CMD_HINT,
    CMD_LIST_GAME,
    CMD_NEXT,
    CMD_NEXT_GAME,
    CMD_NEXT_MARKED,
    CMD_NEXT_CMARKED,
    CMD_NEXT_ROLL,
    CMD_NEXT_ROLLED,
    CMD_PLAY,
    CMD_PREV,
    CMD_PREV_GAME,
    CMD_PREV_MARKED,
    CMD_PREV_CMARKED,
    CMD_PREV_ROLL,
    CMD_PREV_ROLLED,
    CMD_QUIT,
    CMD_REJECT,
    CMD_RELATIONAL_ADD_MATCH,
    CMD_ROLL,
    CMD_ROLLOUT,
    CMD_SET_ANNOTATION_ON,
    CMD_SET_APPEARANCE,
    CMD_SET_MESSAGE_ON,
    CMD_SET_TURN_0,
    CMD_SET_TURN_1,
    CMD_SHOW_CALIBRATION,
    CMD_SHOW_COPYING,
    CMD_SHOW_ENGINE,
    CMD_SHOW_EXPORT,
    CMD_SHOW_HISTORY,
    CMD_SHOW_MARKETWINDOW,
    CMD_SHOW_MATCHEQUITYTABLE,
    CMD_SHOW_KLEINMAN,
    CMD_SHOW_MANUAL_ABOUT,
    CMD_SHOW_MANUAL_WEB,
    CMD_SHOW_ROLLS,
    CMD_SHOW_STATISTICS_MATCH,
    CMD_SHOW_TEMPERATURE_MAP,
    CMD_SHOW_TEMPERATURE_MAP_CUBE,
    CMD_SHOW_SCORE_MAP_CUBE,
    CMD_SHOW_SCORE_MAP_MOVE,
    CMD_SHOW_VERSION,
    CMD_SHOW_WARRANTY,
    CMD_SWAP_PLAYERS,
    NUM_CMDS,
    TOGGLE_GAMELIST,
    TOGGLE_ANALYSIS,
    TOGGLE_COMMENTARY,
    TOGGLE_MESSAGE,
    TOGGLE_THEORY,
    TOGGLE_COMMAND,
    VIEW_TOOLBAR_ICONSONLY,
    VIEW_TOOLBAR_TEXTONLY,
    VIEW_TOOLBAR_BOTH
} gnubgcommand;

/* TRUE if GNUbg is automatically setting the state of a menu item. */
static int fAutoCommand;

#if GTK_CHECK_VERSION(3, 0, 0)
#define GNUBG_STOCK_NEW       "document-new"
#define GNUBG_STOCK_OPEN      "document-open"
#define GNUBG_STOCK_SAVE      "document-save"
#define GNUBG_STOCK_UNDO      "edit-undo"
#define GNUBG_STOCK_PASTE     "edit-paste"
#define GNUBG_STOCK_CLEAR     "edit-clear"
#define GNUBG_STOCK_EXECUTE   "system-run"
#define GNUBG_STOCK_DIRECTORY "folder"
#define GNUBG_STOCK_ADD       "list-add"
#define GNUBG_STOCK_ABOUT     "help-about"
#define GNUBG_STOCK_EDIT      "document-edit"
#else
#define GNUBG_STOCK_NEW       GTK_STOCK_NEW
#define GNUBG_STOCK_OPEN      GTK_STOCK_OPEN
#define GNUBG_STOCK_SAVE      GTK_STOCK_SAVE
#define GNUBG_STOCK_UNDO      GTK_STOCK_UNDO
#define GNUBG_STOCK_PASTE     GTK_STOCK_PASTE
#define GNUBG_STOCK_CLEAR     GTK_STOCK_CLEAR
#define GNUBG_STOCK_EXECUTE   GTK_STOCK_EXECUTE
#define GNUBG_STOCK_DIRECTORY GTK_STOCK_DIRECTORY
#define GNUBG_STOCK_ADD       GTK_STOCK_ADD
#define GNUBG_STOCK_ABOUT     GTK_STOCK_ABOUT
#define GNUBG_STOCK_EDIT      GTK_STOCK_EDIT
#endif

/*
 * Some of the callback functions below, either explicit or
 * constructed with macros, are unused (were they added "just in case" ?)
 * Keep them for reference, but between #if 0 / #endif to avoid
 * compiler warnings.
 */

#if 0
static void
ExecToggleActionCommand_internal(guint UNUSED(iWidgetType), guint UNUSED(iCommand), gchar *szCommand,
                                 gpointer *widget, gpointer *UNUSED(widgetalt), gpointer UNUSED(user_data))
{

    char sz[80];

    if (fAutoCommand)
        return;

    sprintf(sz, "%s %s", szCommand, gtk_toggle_action_get_active(GTK_TOGGLE_ACTION(widget)) ? "on" : "off");
    UserCommand(sz);

    return;
}
#endif

static void
ExecRadioActionCommand_internal(guint UNUSED(iWidgetType), guint iCommand, gchar * UNUSED(szCommand), gpointer * widget,
                                gpointer * UNUSED(widgetalt), gpointer UNUSED(user_data))
{

    char sz[80];
    gint actionID;

    if (fAutoCommand)
        return;

    actionID = gtk_radio_action_get_current_value(GTK_RADIO_ACTION(widget));
    switch (actionID) {

    case CMD_SET_TURN_0:
    case CMD_SET_TURN_1:
        sprintf(sz, "set turn %s", ap[actionID - iCommand].szName);
        UserCommand(sz);
        break;
    }

    return;
}

static void
ExecActionCommand_internal(guint UNUSED(iWidgetType), guint iCommand, gchar * szCommand, gpointer * UNUSED(widget),
                           gpointer * UNUSED(widgetalt), gpointer UNUSED(user_data))
{

    char sz[80];

    if (fAutoCommand)
        return;

    switch (iCommand) {
    case CMD_SET_APPEARANCE:
        BoardPreferences(pwBoard);
        return;

    case CMD_SET_TURN_0:
    case CMD_SET_TURN_1:
        sprintf(sz, "set turn %s", ap[iCommand - CMD_SET_TURN_0].szName);
        UserCommand(sz);
        return;

    case CMD_ANALYSE_MATCH:
        UserCommand("analyse match");
        if (fAutoDB) {
            /* add match to db */
            CommandRelationalAddMatch(NULL);
        }
        UserCommand("show statistics match");
        return;

    default:
        UserCommand(szCommand);
    }
}

#define CREATE_CMD_ACTION_CALLBACK(CMDID, szCommand) \
    static void CMDID##_action_cb ( GtkAction *action, gpointer user_data ) \
    { \
        ExecActionCommand_internal ( 0, CMDID, szCommand, (gpointer)action, NULL, user_data ); \
        return; \
    } ;

#if 0
#define CREATE_CMD_TOGGLE_CALLBACK(CMDID, szCommand) \
    static void CMDID##_toggle_cb ( GtkToggleAction *action, gpointer user_data ) \
    { \
        ExecToggleActionCommand_internal ( 1, CMDID, szCommand, (gpointer)action, NULL, user_data ); \
        return; \
    } ;
#endif

#define CREATE_CMD_RADIO_CALLBACK(CMDID, szCommand) \
    static void CMDID##_radio_cb ( GtkRadioAction *action, GtkRadioAction *current, gpointer user_data ) \
    { \
        ExecRadioActionCommand_internal ( 2, CMDID, szCommand, (gpointer)action, (gpointer)current, user_data ); \
        return; \
    } ;

#if 0
#define CREATE_GENERIC_ACTION_CALLBACK(ACTIONID, callbackfunc) \
    static void ACTIONID##_action_g_cb ( GtkAction *action, gpointer user_data ) \
    { \
        callbackfunc ( 0, ACTIONID, action, NULL, user_data ); \
        return; \
    } ;
#endif

#define CREATE_GENERIC_TOGGLE_CALLBACK(ACTIONID, callbackfunc) \
    static void ACTIONID##_toggle_g_cb ( GtkToggleAction *action, gpointer user_data ) \
    { \
        callbackfunc ( 1, ACTIONID, action, NULL, user_data ); \
        return; \
    } ;

#define CREATE_GENERIC_RADIO_CALLBACK(ACTIONID, callbackfunc) \
    static void ACTIONID##_radio_g_cb ( GtkRadioAction *action, GtkRadioAction *current, gpointer user_data ) \
    { \
        callbackfunc ( 2, ACTIONID, action, current, user_data ); \
        return; \
    } ;

#define CMD_ACTION_CALLBACK_FROMID(CMDID) (GCallback)CMDID##_action_cb

#if 0
#define CMD_TOGGLE_CALLBACK_FROMID(CMDID) (GCallback)CMDID##_toggle_cb
#endif

#define CMD_RADIO_CALLBACK_FROMID(CMDID)  (GCallback)CMDID##_radio_cb

#if 0
#define GENERIC_ACTION_CALLBACK_FROMID(ACTIONID) (GCallback)ACTIONID##_action_g_cb
#endif

#define GENERIC_TOGGLE_CALLBACK_FROMID(ACTIONID) (GCallback)ACTIONID##_toggle_g_cb
#define GENERIC_RADIO_CALLBACK_FROMID(ACTIONID)  (GCallback)ACTIONID##_radio_g_cb

/* Create callback functions for all the commands. These do no need to be in any particular order */
CREATE_CMD_ACTION_CALLBACK(CMD_ACCEPT, "accept");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_CLEAR_MOVE, "analyse clear move");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_CLEAR_GAME, "analyse clear game");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_CLEAR_MATCH, "analyse clear match");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_MOVE, "analyse move");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_GAME, "analyse game");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_MATCH, "analyse match");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_ROLLOUT_CUBE, "analyse rollout cube");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_ROLLOUT_MOVE, "analyse rollout move");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_ROLLOUT_GAME, "analyse rollout game");
CREATE_CMD_ACTION_CALLBACK(CMD_ANALYSE_ROLLOUT_MATCH, "analyse rollout match");
CREATE_CMD_ACTION_CALLBACK(CMD_CLEAR_TURN, "clear turn");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_CUBE_CLEAR, "cmark cube clear");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_CUBE_SHOW, "cmark cube show");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_MOVE_CLEAR, "cmark move clear");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_MOVE_SHOW, "cmark move show");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_GAME_CLEAR, "cmark game clear");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_GAME_SHOW, "cmark game show");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_MATCH_CLEAR, "cmark match clear");
CREATE_CMD_ACTION_CALLBACK(CMD_CMARK_MATCH_SHOW, "cmark match show");
CREATE_CMD_ACTION_CALLBACK(CMD_END_GAME, "end game");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_DECLINE, "decline");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_DOUBLE, "double");
CREATE_CMD_ACTION_CALLBACK(CMD_EVAL, "eval");
CREATE_CMD_ACTION_CALLBACK(CMD_HELP, "help");
CREATE_CMD_ACTION_CALLBACK(CMD_HINT, "hint");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_LIST_GAME, "list game");
CREATE_CMD_ACTION_CALLBACK(CMD_NEXT, "next");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_NEXT_GAME, "next game");
CREATE_CMD_ACTION_CALLBACK(CMD_NEXT_MARKED, "next marked");
CREATE_CMD_ACTION_CALLBACK(CMD_NEXT_CMARKED, "next cmarked");
CREATE_CMD_ACTION_CALLBACK(CMD_NEXT_ROLL, "next roll");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_NEXT_ROLLED, "next rolled");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_PLAY, "play");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_PREV, "previous");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_PREV_GAME, "previous game");
CREATE_CMD_ACTION_CALLBACK(CMD_PREV_MARKED, "previous marked");
CREATE_CMD_ACTION_CALLBACK(CMD_PREV_CMARKED, "previous cmarked");
CREATE_CMD_ACTION_CALLBACK(CMD_PREV_ROLL, "previous roll");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_PREV_ROLLED, "previous rolled");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_QUIT, "quit");
CREATE_CMD_ACTION_CALLBACK(CMD_REJECT, "reject");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_RELATIONAL_ADD_MATCH, "relational add match");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_ROLL, "roll");
CREATE_CMD_ACTION_CALLBACK(CMD_ROLLOUT, "rollout");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_SET_ANNOTATION_ON, "set annotation on");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_SET_APPEARANCE, NULL);   /* set appearance */
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_SET_MESSAGE_ON, "set message on");
CREATE_CMD_ACTION_CALLBACK(CMD_SET_TURN_0, NULL);       /* set turn 0 */
CREATE_CMD_ACTION_CALLBACK(CMD_SET_TURN_1, NULL);       /* set turn 1 */
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_CALIBRATION, "show calibration");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_COPYING, "show copying");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_ENGINE, "show engine");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_EXPORT, "show export");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_HISTORY, "show history");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_MARKETWINDOW, "show marketwindow");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_MATCHEQUITYTABLE, "show matchequitytable");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_KLEINMAN, "show kleinman"); /* opens race theory window */
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_MANUAL_ABOUT, "show manual about");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_MANUAL_WEB, "show manual web");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_ROLLS, "show rolls");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_STATISTICS_MATCH, "show statistics match");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_TEMPERATURE_MAP, "show temperaturemap");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_TEMPERATURE_MAP_CUBE, "show temperaturemap =cube");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_SCORE_MAP_CUBE, "show scoremap");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_SCORE_MAP_MOVE, "show scoremap =move");
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_VERSION, "show version");
#if 0
CREATE_CMD_ACTION_CALLBACK(CMD_SHOW_WARRANTY, "show warranty");
#endif
CREATE_CMD_ACTION_CALLBACK(CMD_SWAP_PLAYERS, "swap players");
CREATE_GENERIC_TOGGLE_CALLBACK(TOGGLE_GAMELIST, TogglePanel);
CREATE_GENERIC_TOGGLE_CALLBACK(TOGGLE_COMMENTARY, TogglePanel);
CREATE_GENERIC_TOGGLE_CALLBACK(TOGGLE_MESSAGE, TogglePanel);
CREATE_GENERIC_TOGGLE_CALLBACK(TOGGLE_ANALYSIS, TogglePanel);
CREATE_GENERIC_TOGGLE_CALLBACK(TOGGLE_THEORY, TogglePanel);
CREATE_GENERIC_TOGGLE_CALLBACK(TOGGLE_COMMAND, TogglePanel);
CREATE_GENERIC_RADIO_CALLBACK(VIEW_TOOLBAR_ICONSONLY, ToolbarStyle);
CREATE_CMD_RADIO_CALLBACK(CMD_SET_TURN_0, NULL);

typedef struct {
    const char *title;
    evalcontext *esChequer;
    movefilter *mfChequer;
    evalcontext *esCube;
    movefilter *mfCube;
    GtkWidget *pwCube, *pwChequer, *pwOptionMenu, *pwSettingWidgets;
    int cubeDisabled;
    int fWeakLevels;
    int fPlus;                  /* offer the analysis-only levels Wave, Deep, Fathom and Apex */
    GtkWidget *pwDescription;   /* description of the selected level (analysis settings only), or NULL */
} AnalysisDetails;

/* The predefined levels Wave, Deep, Fathom and Apex are offered in the analysis settings only. The combo boxes list the
 * predefined settings in order, leaving it out where it is not offered; these helpers translate
 * between the position in the combo box and the index in aecSettings. nFirst is the first
 * setting shown (0, or SETTINGS_0PLY when the weak levels are left out). */
#define SETTING_HIDDEN(i, fPlus) \
    (!(fPlus) && ((i) == SETTINGS_INSIGHT || (i) == SETTINGS_DEEP || (i) == SETTINGS_ULTIMATE || (i) == SETTINGS_APEX))

static int
SettingToCombo(const int iSetting, const int fPlus, const int nFirst)
{
    int j, c = 0;

    if (iSetting < nFirst || SETTING_HIDDEN(iSetting, fPlus))
        return -1;
    for (j = nFirst; j < iSetting; j++)
        if (!SETTING_HIDDEN(j, fPlus))
            c++;
    return c;
}

/* returns NUM_SETTINGS for the "user defined" entry */
static int
ComboToSetting(const int iCombo, const int fPlus, const int nFirst)
{
    int j, c = 0;

    for (j = nFirst; j < NUM_SETTINGS; j++) {
        if (SETTING_HIDDEN(j, fPlus))
            continue;
        if (c++ == iCombo)
            return j;
    }
    return NUM_SETTINGS;
}

/* number of predefined settings in the combo box (the "user defined" entry follows) */
static int
ComboCount(const int fPlus, const int nFirst)
{
    int j, c = 0;

    for (j = nFirst; j < NUM_SETTINGS; j++)
        if (!SETTING_HIDDEN(j, fPlus))
            c++;
    return c;
}

typedef struct {

    evalsetup esChequer;
    evalsetup esCube;
    movefilter aamf[MAX_FILTER_PLIES][MAX_FILTER_PLIES];

    evalsetup esEvalChequer;
    evalsetup esEvalCube;
    movefilter aaEvalmf[MAX_FILTER_PLIES][MAX_FILTER_PLIES];

    GtkWidget *pwNoteBook;
    GtkAdjustment *apadjSkill[3], *apadjLuck[4];
    GtkWidget *pwMoves, *pwCube, *pwLuck, *pwHintSame, *pwCubeSummary;
    GtkWidget *apwAnalysePlayers[2];
    GtkWidget *pwAutoDB;
    GtkWidget *pwBackgroundAnalysis;
    GtkWidget *pwMovesShown;    /* how many moves the analysis card shows */
    GtkWidget *apwAnalyzeFileSetting[NUM_AnalyzeFileSettings];

    GtkWidget *pwScoreMap;
    GtkWidget *apwScoreMapPly[NUM_PLY];
    GtkWidget *apwScoreMapMatchLength[NUM_MATCH_LENGTH];
    GtkWidget *apwScoreMapLabel[NUM_LABEL];
    GtkWidget *apwScoreMapJacoby[NUM_JACOBY];
    GtkWidget *apwScoreMapCubeEquityDisplay[NUM_CUBEDISP];
    GtkWidget *apwScoreMapMoveEquityDisplay[NUM_MOVEDISP];
    GtkWidget *apwScoreMapColour[NUM_COLOUR];
    GtkWidget *apwScoreMapLayout[NUM_LAYOUT];

    /* defining these just to be able to g_free them */
    AnalysisDetails *pAnalDetailSettings1;
    AnalysisDetails *pAnalDetailSettings2;

} analysiswidget;

/* A dummy widget that can grab events when others shouldn't see them. */
GtkWidget *pwGrab;
GtkWidget *pwOldGrab;

GtkWidget *pwBoard;
GtkWidget *pwMain = NULL;
static GtkWidget *pwMenuBar;
GtkWidget *pwToolbar;

static GtkWidget *pwStatus;
static GtkWidget *pwIDBox;
GtkWidget *pwGnubgID;
static GtkWidget *pwProgress;
GtkWidget *pwMessageText;
GtkWidget *pwPanelVbox;
GtkWidget *pwAnalysis;
GtkWidget *pwCommentary;
static moverecord *pmrAnnotation;
GtkAccelGroup *pagMain;
GtkUIManager *puim = NULL;
guint nNextTurn = 0;            /* GTK idle function */
static guint idOutput, idProgress;
int fTTY = TRUE;
int fGUISetWindowPos = TRUE;
int frozen = FALSE;
static GString *output_str = NULL;
static int fullScreenOnStartup = FALSE;

static guint nStdin, nDisabledCount = 1;
static GIOChannel *pStdin;

/* Save state of windows for full screen */
static int showingPanels, showingIDs, maximised;


static gulong grabIdSignal;
static int suspendCount = 0;
static GtkWidget *grabbedWidget;

/* Language selection code */
static GtkWidget *curSel;
static GtkWidget *pwLangDialog, *pwLangRadio1, *pwLangRadio2, *pwLangTable;

static GtkWidget *pwHelpTree, *pwHelpLabel;

GtkWidget *hpaned;
static GtkWidget *pwGameBox;
static GtkWidget *pwPanelGameBox;
static GtkWidget *pwEventBox;
static int panelSize = 325;
static GtkWidget *pwStop;


extern void
GTKSuspendInput(void)
{
    if (!fX)
        return;

    /* when the fBackgroundAnalysis global variable is set, we allow the user to
     * (1) continue browsing and (2) stop the computation;
     * else we grab the focus and kill any user input
     */
    if (!fBackgroundAnalysis) {
        if (suspendCount == 0 && pwGrab && GDK_IS_WINDOW(gtk_widget_get_window(pwGrab))) {
            /* Grab events so that the board window knows this is a re-entrant */
            /*  call, and won't allow commands like roll, move or double. */
            grabbedWidget = pwGrab;
            if (pwGrab == pwStop) {
                gtk_widget_grab_focus(pwStop);
                gtk_widget_set_sensitive(pwStop, TRUE);
            }
            gtk_grab_add(pwGrab);
            grabIdSignal = g_signal_connect_after(G_OBJECT(pwGrab), "key-press-event", G_CALLBACK(gtk_true), NULL);
        }

        /* Don't check stdin here; readline isn't ready yet. */
        GTKDisallowStdin();
    } else {
        if (pwGrab == pwStop) {
            gtk_widget_grab_focus(pwStop);
            gtk_widget_set_sensitive(pwStop, TRUE);
        }
    }
    suspendCount++;
}

extern void
GTKResumeInput(void)
{
    if (!fX)
        return;
    g_assert(suspendCount > 0);
    suspendCount--;
    if (suspendCount == 0) {
        if (GTK_IS_WIDGET(grabbedWidget) && gtk_widget_has_grab(grabbedWidget)) {
            if (g_signal_handler_is_connected(G_OBJECT(grabbedWidget), grabIdSignal))
                g_signal_handler_disconnect(G_OBJECT(grabbedWidget), grabIdSignal);
            gtk_grab_remove(grabbedWidget);
        }
        if (pwGrab == pwStop)
            gtk_widget_set_sensitive(pwStop, FALSE);
    }

    GTKAllowStdin();
}

static gboolean
StdinReadNotify(GIOChannel * UNUSED(source), GIOCondition UNUSED(cond), gpointer UNUSED(p))
{
#if defined(HAVE_LIB_READLINE)
    /* Handle "next turn" processing before more input (otherwise we might
     * not even have a readline handler installed!) */
    while (nNextTurn)
        NextTurnNotify(NULL);

    rl_callback_read_char();

    return TRUE;
#else
    char sz[2048], *pch;

    while (nNextTurn)
        NextTurnNotify(NULL);

    if (fgets(sz, sizeof(sz), stdin) == NULL) {
        if (!isatty(STDIN_FILENO))
            exit(EXIT_SUCCESS);

        PromptForExit();
        return TRUE;
    }

    if ((pch = strchr(sz, '\n')))
        *pch = 0;

    MT_SafeSet(&fInterrupt, FALSE);

    HandleCommand(sz, acTop);

    ResetInterrupt();

    if (nNextTurn)
        fNeedPrompt = TRUE;
    else
        Prompt();

    return TRUE;
#endif
}


extern void
GTKAllowStdin(void)
{

    if (!fTTY || !nDisabledCount)
        return;

    if (!--nDisabledCount) {
        pStdin = g_io_channel_unix_new(STDIN_FILENO);
        nStdin = g_io_add_watch_full(pStdin, G_PRIORITY_HIGH, G_IO_IN | G_IO_PRI, StdinReadNotify, NULL, NULL);
    }
}

extern void
GTKDisallowStdin(void)
{

    if (!fTTY)
        return;

    nDisabledCount++;

    if (nStdin) {
        g_source_remove(nStdin);
        g_io_channel_unref(pStdin);
        nStdin = 0;
    }
}

int fEndDelay;

extern void
GTKDelay(void)
{

    GTKSuspendInput();

    while (!fEndDelay && !MT_SafeGet(&fInterrupt))
        gtk_main_iteration();

    fEndDelay = FALSE;

    GTKResumeInput();
}


static void
gui_clear_turn(GtkWidget * UNUSED(pw), GtkWidget * dialog)
{
    if (dialog)
        gtk_widget_destroy(dialog);
    CommandClearTurn(NULL);
}

extern int
GTKGetManualDice(unsigned int an[2])
{
    GtkWidget *dialog;
    GtkWidget *dice;
    GtkWidget *buttons;
    GtkWidget *clear;
    BoardData *bd = BOARD(pwBoard)->board_data;

    manualDiceType mdt;
    if (ToolbarIsEditing(pwToolbar))
        mdt = MT_EDIT;
    else if (plLastMove && ((moverecord *) plLastMove->p)->mt == MOVE_GAMEINFO)
        mdt = MT_FIRSTMOVE;
    else
        mdt = MT_STANDARD;

    dialog = GTKCreateDialog(_("SHARK - Dice"), DT_INFO, NULL,
                             DIALOG_FLAG_MODAL | DIALOG_FLAG_CLOSEBUTTON, NULL, NULL);
    dice = board_dice_widget(BOARD(pwBoard), mdt);

    gtk_container_add(GTK_CONTAINER(DialogArea(dialog, DA_MAIN)), dice);

    buttons = DialogArea(dialog, DA_BUTTONS);
    clear = gtk_button_new_with_label(_("Clear Dice"));
    gtk_container_add(GTK_CONTAINER(buttons), clear);
    g_signal_connect(G_OBJECT(clear), "clicked", G_CALLBACK(gui_clear_turn), dialog);
    gtk_widget_set_sensitive(GTK_WIDGET(clear), bd->diceShown == DICE_ON_BOARD);

    g_object_set_data(G_OBJECT(dice), "user_data", an);
    an[0] = 0;

    GTKRunDialog(dialog);

    if (mdt == MT_EDIT && an[0]) {
        if (an[0] > an[1] && bd->turn != -1)
            UserCommand("set turn 0");
        else if (an[0] < an[1] && bd->turn != 1)
            UserCommand("set turn 1");
    }

    return an[0] ? 0 : -1;
}

extern void
GTKSetDice(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    unsigned int an[2];

    if (!GTKGetManualDice(an)) {
        char sz[13];            /* "set dice x y" */

        sprintf(sz, "set dice %u %u", an[0], an[1]);
        UserCommand(sz);
    }
}

extern void
GTKSetCube(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    gchar *sz;
    GtkWidget *pwDialog, *pwCube;
    int an[2];
    int valChanged;

    if (ms.gs != GAME_PLAYING || ms.fCrawford || !ms.fCubeUse)
        return;

    pwDialog = GTKCreateDialog(_("SHARK - Cube"), DT_INFO,
                               NULL, DIALOG_FLAG_MODAL | DIALOG_FLAG_CLOSEBUTTON, NULL, NULL);
    pwCube = board_cube_widget(BOARD(pwBoard));

    an[0] = -1;

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwCube);
    g_object_set_data(G_OBJECT(pwCube), "user_data", an);

    g_signal_connect(G_OBJECT(pwCube), "destroy", G_CALLBACK(DestroySetCube), pwDialog);

    GTKRunDialog(pwDialog);

    if (an[0] < 0)
        return;

    valChanged = (1 << an[0] != ms.nCube);
    if (valChanged) {
        sz = g_strdup_printf("set cube value %d", 1 << an[0]);
        UserCommand(sz);
        g_free(sz);
    }

    if (an[1] != ms.fCubeOwner) {
        if (an[1] >= 0) {
            sz = g_strdup_printf("set cube owner %d", an[1]);
            UserCommand(sz);
            g_free(sz);
        } else
            UserCommand("set cube centre");
    }
}

static int fAutoCommentaryChange;

extern void
CommentaryChanged(GtkWidget * UNUSED(pw), GtkTextBuffer * buffer)
{

    char *pch;
    GtkTextIter begin, end;

    if (fAutoCommentaryChange)
        return;

    g_assert(pmrAnnotation);

    /* FIXME Copying the entire text every time it's changed is horribly
     * inefficient, but the only alternatives seem to be lazy copying
     * (which is much harder to get right) or requiring a specific command
     * to update the text (which is probably inconvenient for the user). */

    if (pmrAnnotation->sz)
        g_free(pmrAnnotation->sz);

    gtk_text_buffer_get_bounds(buffer, &begin, &end);
    pch = gtk_text_buffer_get_text(buffer, &begin, &end, FALSE);
    /* This copy is absolutely disgusting, but is necessary because GTK
     * insists on giving us something allocated with g_malloc() instead
     * of malloc(). */
    pmrAnnotation->sz = g_strdup(pch);
    g_free(pch);
}

extern void
GTKFreeze(void)
{

    frozen = TRUE;
}

extern void
GTKThaw(void)
{

    frozen = FALSE;
    /* Make sure analysis window is correct */
    if (plLastMove)
        GTKSetMoveRecord(plLastMove->p);
    GL_Redraw();
}

static GtkWidget *
ResignAnalysis(float arResign[NUM_ROLLOUT_OUTPUTS], int nResigned, evalsetup * pesResign)
{

    cubeinfo ci;
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwGrid = gtk_grid_new();
#else
    GtkWidget *pwTable = gtk_table_new(3, 2, FALSE);
#endif
    GtkWidget *pwLabel;

    float rAfter, rBefore;

    char sz[64];

    if (pesResign->et == EVAL_NONE)
        return NULL;

    GetMatchStateCubeInfo(&ci, &ms);


    /* First column with text */

    pwLabel = gtk_label_new(_("Equity before resignation: "));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwLabel, GTK_ALIGN_START);
    gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 0, 0, 1, 1);
    gtk_widget_set_hexpand(pwLabel, TRUE);
    gtk_widget_set_vexpand(pwLabel, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pwLabel, 8);
    gtk_widget_set_margin_end(pwLabel, 8);
#else
    gtk_widget_set_margin_left(pwLabel, 8);
    gtk_widget_set_margin_right(pwLabel, 8);
#endif
    gtk_widget_set_margin_top(pwLabel, 2);
    gtk_widget_set_margin_bottom(pwLabel, 2);
#else
    gtk_misc_set_alignment(GTK_MISC(pwLabel), 0, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 0, 1, 0, 1, GTK_FILL | GTK_EXPAND, GTK_FILL | GTK_EXPAND, 8, 2);
#endif

    pwLabel = gtk_label_new(_("Equity after resignation: "));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwLabel, GTK_ALIGN_START);
    gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 0, 1, 1, 1);
    gtk_widget_set_hexpand(pwLabel, TRUE);
    gtk_widget_set_vexpand(pwLabel, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pwLabel, 8);
    gtk_widget_set_margin_end(pwLabel, 8);
#else
    gtk_widget_set_margin_left(pwLabel, 8);
    gtk_widget_set_margin_right(pwLabel, 8);
#endif
    gtk_widget_set_margin_top(pwLabel, 2);
    gtk_widget_set_margin_bottom(pwLabel, 2);
#else
    gtk_misc_set_alignment(GTK_MISC(pwLabel), 0, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 0, 1, 1, 2, GTK_FILL | GTK_EXPAND, GTK_FILL | GTK_EXPAND, 8, 2);
#endif

    pwLabel = gtk_label_new(_("Difference: "));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwLabel, GTK_ALIGN_START);
    gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 0, 2, 1, 1);
    gtk_widget_set_hexpand(pwLabel, TRUE);
    gtk_widget_set_vexpand(pwLabel, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pwLabel, 8);
    gtk_widget_set_margin_end(pwLabel, 8);
#else
    gtk_widget_set_margin_left(pwLabel, 8);
    gtk_widget_set_margin_right(pwLabel, 8);
#endif
    gtk_widget_set_margin_top(pwLabel, 2);
    gtk_widget_set_margin_bottom(pwLabel, 2);
#else
    gtk_misc_set_alignment(GTK_MISC(pwLabel), 0, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 0, 1, 2, 3, GTK_FILL | GTK_EXPAND, GTK_FILL | GTK_EXPAND, 8, 2);
#endif

    /* Second column: equities/mwc */

    getResignEquities(arResign, &ci, nResigned, &rBefore, &rAfter);

    if (fOutputMWC && ms.nMatchTo)
        sprintf(sz, "%6.2f%%", eq2mwc(rBefore, &ci) * 100.0f);
    else
        sprintf(sz, "%+6.3f", rBefore);

    pwLabel = gtk_label_new(sz);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwLabel, GTK_ALIGN_END);
    gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 1, 0, 1, 1);
    gtk_widget_set_hexpand(pwLabel, TRUE);
    gtk_widget_set_vexpand(pwLabel, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pwLabel, 8);
    gtk_widget_set_margin_end(pwLabel, 8);
#else
    gtk_widget_set_margin_left(pwLabel, 8);
    gtk_widget_set_margin_right(pwLabel, 8);
#endif
    gtk_widget_set_margin_top(pwLabel, 2);
    gtk_widget_set_margin_bottom(pwLabel, 2);
#else
    gtk_misc_set_alignment(GTK_MISC(pwLabel), 1, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 1, 2, 0, 1, GTK_FILL | GTK_EXPAND, GTK_FILL | GTK_EXPAND, 8, 2);
#endif


    if (fOutputMWC && ms.nMatchTo)
        sprintf(sz, "%6.2f%%", eq2mwc(rAfter, &ci) * 100.0f);
    else
        sprintf(sz, "%+6.3f", rAfter);

    pwLabel = gtk_label_new(sz);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwLabel, GTK_ALIGN_END);
    gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 1, 1, 1, 1);
    gtk_widget_set_hexpand(pwLabel, TRUE);
    gtk_widget_set_vexpand(pwLabel, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pwLabel, 8);
    gtk_widget_set_margin_end(pwLabel, 8);
#else
    gtk_widget_set_margin_left(pwLabel, 8);
    gtk_widget_set_margin_right(pwLabel, 8);
#endif
    gtk_widget_set_margin_top(pwLabel, 2);
    gtk_widget_set_margin_bottom(pwLabel, 2);
#else
    gtk_misc_set_alignment(GTK_MISC(pwLabel), 1, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 1, 2, 1, 2, GTK_FILL | GTK_EXPAND, GTK_FILL | GTK_EXPAND, 8, 2);
#endif


    if (fOutputMWC && ms.nMatchTo)
        sprintf(sz, "%+6.2f%%", (eq2mwc(rAfter, &ci) - eq2mwc(rBefore, &ci)) * 100.0f);
    else
        sprintf(sz, "%+6.3f", rAfter - rBefore);

    pwLabel = gtk_label_new(sz);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pwLabel, GTK_ALIGN_END);
    gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 1, 2, 1, 1);
    gtk_widget_set_hexpand(pwLabel, TRUE);
    gtk_widget_set_vexpand(pwLabel, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pwLabel, 8);
    gtk_widget_set_margin_end(pwLabel, 8);
#else
    gtk_widget_set_margin_left(pwLabel, 8);
    gtk_widget_set_margin_right(pwLabel, 8);
#endif
    gtk_widget_set_margin_top(pwLabel, 2);
    gtk_widget_set_margin_bottom(pwLabel, 2);
#else
    gtk_misc_set_alignment(GTK_MISC(pwLabel), 1, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 1, 2, 2, 3, GTK_FILL | GTK_EXPAND, GTK_FILL | GTK_EXPAND, 8, 2);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    return pwGrid;
#else
    return pwTable;
#endif
}



GtkWidget *pwMoveAnalysis = NULL;

static GtkWidget *
luck_label(lucktype lt)
{
    GtkWidget *label;
    gchar *markup;
    const gchar *skill;
    const gchar *color[N_LUCKS] = { "red", "orange", "black", "green", "white" };

    label = gtk_label_new(NULL);
    skill = aszLuckType[lt] ? gettext(aszLuckType[lt]) : "";
    markup =
        g_strdup_printf("<span foreground=\"%s\" background=\"black\" weight=\"bold\">%s</span>", color[lt], skill);
    gtk_label_set_markup(GTK_LABEL(label), markup);
    g_free(markup);
    return label;
}

static GtkWidget *
skill_label(skilltype st)
{
    GtkWidget *label;
    gchar *markup;
    const gchar *skill;
    const gchar *color[N_SKILLS] = { "red", "orange", "yellow", "black" };

    label = gtk_label_new(NULL);
    skill = aszSkillType[st] ? gettext(aszSkillType[st]) : "";
    markup =
        g_strdup_printf("<span foreground=\"%s\" background=\"black\" weight=\"bold\">%s</span>", color[st], skill);
    gtk_label_set_markup(GTK_LABEL(label), markup);
    g_free(markup);
    return label;
}

/* label for a "good move" mark: great (!) or brilliant (!!);
 * an empty label when there is none */
static GtkWidget *
good_move_label(int nGood)
{
    static const char *const aszName[3] = { "", N_("great move !"), N_("brilliant move !!") };
    static const char *const aszColor[3] = { "black", "#4FD1C5", "#0E8F88" };
    GtkWidget *label = gtk_label_new(NULL);
    gchar *markup;

    if (nGood < 1 || nGood > 2)
        return label;

    markup = g_strdup_printf("<span foreground=\"%s\" background=\"black\" weight=\"bold\">%s</span>",
                             aszColor[nGood], gettext(aszName[nGood]));
    gtk_label_set_markup(GTK_LABEL(label), markup);
    g_free(markup);
    return label;
}

#if GTK_CHECK_VERSION(3,0,0)
/* Quality labels of the analysis card (right panel redesign): small coloured tags with words.
 * mark: 1 best, 2 great, 3 brilliant, 4 minor mistake, 5 mistake, 6 blunder (as in the move list). */
static GtkWidget *
quality_tag(int mark)
{
    static const char *const aszText[7] = {
        "", N_("Best move"), N_("Great move"), N_("Brilliant move"),
        N_("Minor mistake"), N_("Mistake"), N_("Blunder")
    };
    static const char *const aszClass[7] = {
        "", "gnubg-tag-best", "gnubg-tag-great", "gnubg-tag-brilliant",
        "gnubg-tag-minor", "gnubg-tag-mistake", "gnubg-tag-blunder"
    };
    GtkWidget *label;
    GtkStyleContext *sc;

    if (mark < 1 || mark > 6)
        return NULL;
    label = gtk_label_new(gettext(aszText[mark]));
    sc = gtk_widget_get_style_context(label);
    gtk_style_context_add_class(sc, "gnubg-tag");
    gtk_style_context_add_class(sc, aszClass[mark]);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    return label;
}

/* cube skill for the card: only mistakes get a tag (same words as for checker play) */
static GtkWidget *
cube_quality_tag(skilltype st)
{
    GtkWidget *tag = NULL;

    if (st == SKILL_DOUBTFUL)
        tag = quality_tag(4);
    else if (st == SKILL_BAD)
        tag = quality_tag(5);
    else if (st == SKILL_VERYBAD)
        tag = quality_tag(6);
    return tag ? tag : gtk_label_new("");
}
#endif

/* Fixed height (pixels) of the analysis area in the docked panel: room for the first three moves plus
 * the move the player made (about 56 px each), the hidden tool row when it is shown and the tab strip
 * at the bottom. The same value is used with and without the Checker / Cube tabs. */
#define ANALYSIS_PANEL_HEIGHT 330
/* height of the whole analysis card (header + tabs + table); the same for every kind of move record */
#define ANALYSIS_CARD_HEIGHT 410

static gboolean
ScrollListIdle(gpointer UNUSED(p))
{
    GL_ScrollToCurrent();
    return FALSE;
}

#if GTK_CHECK_VERSION(3,0,0)
/* Short name of a predefined analysis level: "2-ply", "Wave", ... (the settings are named like "2ply") */
static gchar *
AnalysisLevelName(int iSetting)
{
    const char *sz = Q_(aszSettings[iSetting]);

    if (g_ascii_isdigit(sz[0]) && !strcmp(sz + 1, "ply"))
        return g_strdup_printf("%c-%s", sz[0], _("ply"));
    return g_strdup(sz);
}

/* the evaluation the analysis of a move record was made with */
static const evalsetup *
AnalysisLevelSetup(const moverecord * pmr)
{
    const evalsetup *pes = &pmr->esChequer;

    if (pes->et != EVAL_EVAL && pmr->ml.cMoves)
        pes = &pmr->ml.amMoves[0].esMove;
    return pes;
}

/* index of the predefined setting the move was analysed at, or -1 */
static int
AnalysisLevelIndex(const moverecord * pmr)
{
    const evalsetup *pes = AnalysisLevelSetup(pmr);
    int i;

    if (pes->et != EVAL_EVAL)
        return -1;
    for (i = 0; i < NUM_SETTINGS; i++)
        if (!cmp_evalcontext(&aecSettings[i], &pes->ec))
            return i;
    return -1;
}

/* Text of the level button next to the tabs of the analysis card */
static gchar *
AnalysisLevelText(const moverecord * pmr)
{
    const evalsetup *pes = AnalysisLevelSetup(pmr);
    int i;

    if (pes->et == EVAL_ROLLOUT)
        return g_strdup(_("Rollout"));
    if (pes->et != EVAL_EVAL)
        return g_strdup("");
    if ((i = AnalysisLevelIndex(pmr)) >= 0)
        return AnalysisLevelName(i);
    return g_strdup_printf("%u-%s", pes->ec.nPlies, _("ply"));
}

/* The level button opens a menu: the analysis levels from weak to strong (choosing one analyses the shown
 * position again at that level), "Rollout", and "More tools" (the old tool row, hidden by default). */
static GtkWidget *pwLevelMenu = NULL;

static void
LevelItemActivate(GtkWidget * UNUSED(pw), gpointer data)
{
    AnalyseMoveAtLevel(GPOINTER_TO_INT(data));
}

/* page of the notebook that is shown, and the page widgets that were stored when the card was built */
static GtkWidget *
LevelCurrentPage(GtkWidget * pwNb, GtkWidget ** ppwMove, GtkWidget ** ppwCube)
{
    GtkNotebook *pn = GTK_NOTEBOOK(pwNb);
    GtkWidget *pwCur = gtk_notebook_get_nth_page(pn, gtk_notebook_get_current_page(pn));

    *ppwMove = g_object_get_data(G_OBJECT(pwNb), "move-page");
    *ppwCube = g_object_get_data(G_OBJECT(pwNb), "cube-page");
    return pwCur;
}

static void
LevelRolloutActivate(GtkWidget * UNUSED(pw), gpointer pwNb)
{
    GtkWidget *pwMove, *pwCube;
    GtkWidget *pwCur = LevelCurrentPage(GTK_WIDGET(pwNb), &pwMove, &pwCube);

    if (pwMove && pwCur == pwMove)
        MoveListRolloutShown(pwMove, GTK_WIDGET(pwNb));
    else if (pwCube)
        CubeCardRollout(pwCube, GTK_WIDGET(pwNb));
}

static void
LevelButtonClicked(GtkWidget * pwButton, gpointer pwNb)
{
    int iCur = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pwNb), "level-index")) - 1;
    GtkWidget *item;
    int i;

    if (pwLevelMenu)
        gtk_widget_destroy(pwLevelMenu);
    pwLevelMenu = gtk_menu_new();

    /* 0-ply ... 4-ply and the Shark levels, weakest first (the order of the predefined settings) */
    for (i = 4; i < NUM_SETTINGS; i++) {
        gchar *sz = AnalysisLevelName(i);

        item = gtk_check_menu_item_new_with_label(sz);
        g_free(sz);
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item), i == iCur);
        g_signal_connect(item, "activate", G_CALLBACK(LevelItemActivate), GINT_TO_POINTER(i));
        gtk_menu_shell_append(GTK_MENU_SHELL(pwLevelMenu), item);
    }

    gtk_menu_shell_append(GTK_MENU_SHELL(pwLevelMenu), gtk_separator_menu_item_new());
    item = gtk_menu_item_new_with_label(_("Rollout"));
    g_signal_connect(item, "activate", G_CALLBACK(LevelRolloutActivate), pwNb);
    gtk_menu_shell_append(GTK_MENU_SHELL(pwLevelMenu), item);


    gtk_widget_show_all(pwLevelMenu);
#if GTK_CHECK_VERSION(3,22,0)
    gtk_menu_popup_at_widget(GTK_MENU(pwLevelMenu), pwButton, GDK_GRAVITY_NORTH_EAST, GDK_GRAVITY_SOUTH_EAST, NULL);
#else
    gtk_menu_popup(GTK_MENU(pwLevelMenu), NULL, NULL, NULL, NULL, 0, gtk_get_current_event_time());
#endif
}
#endif

#if GTK_CHECK_VERSION(3,0,0)
/* Header of the analysis card (Shark look): the dice, a luck tag (only for a lucky or unlucky roll) with the luck
 * value, the move that was played on the right, and under it the quality tags of the move and of the cube
 * decision.  Replaces the old grid with "Rolled 66 (+0,541)", the black luck label and "Moved ...". */
static GtkWidget *
AnalysisHeader(const moverecord * pmr, cubeinfo * pci)
{
    static const char *const aszLuckClass[N_LUCKS] = {
        "gnubg-luck-veryunlucky", "gnubg-luck-unlucky", "", "gnubg-luck-lucky", "gnubg-luck-verylucky"
    };
    GtkWidget *pwVbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *pwHead = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *pwLeft = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *pwRight = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *pw;
    GtkStyleContext *sc;
    char sz[64], szMove[FORMATEDMOVESIZE];
    int k, mark = GL_ChequerMark((void *) pmr);

    gtk_widget_set_margin_start(pwVbox, 8);
    gtk_widget_set_margin_end(pwVbox, 8);
    gtk_widget_set_margin_top(pwVbox, 4);
    gtk_widget_set_margin_bottom(pwVbox, 4);

    /* dice */
    for (k = 0; k < 2; k++) {
        g_snprintf(sz, sizeof sz, "%u", k ? MIN(pmr->anDice[0], pmr->anDice[1]) : MAX(pmr->anDice[0], pmr->anDice[1]));
        pw = gtk_label_new(sz);
        gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-die");
        gtk_box_pack_start(GTK_BOX(pwLeft), pw, FALSE, FALSE, 0);
    }

    /* luck: a tag for a lucky / unlucky roll, then the value */
    if (pmr->rLuck != ERR_VAL) {
        if (pmr->nSharkBite > 0) {
            /* the roll was picked by Shark Bite: a "Shark Bite" tag and, next to it, a box with the rank of the roll
             * among the opponent's 21 rolls; no lucky / unlucky tag then */
            pw = gtk_label_new(_("Shark Bite"));
            sc = gtk_widget_get_style_context(pw);
            gtk_style_context_add_class(sc, "gnubg-luck");
            gtk_style_context_add_class(sc, "gnubg-sharkbite");
            gtk_box_pack_start(GTK_BOX(pwLeft), pw, FALSE, FALSE, 0);
            g_snprintf(sz, sizeof sz, "%u", pmr->nSharkBite);
            pw = gtk_label_new(sz);
            gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-die");
            gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-sharkbite-rank");
            gtk_box_pack_start(GTK_BOX(pwLeft), pw, FALSE, FALSE, 0);
        } else if (pmr->lt >= 0 && pmr->lt < N_LUCKS && pmr->lt != LUCK_NONE && aszLuckType[pmr->lt]) {
            gchar *szLuck = g_strdup(gettext(aszLuckType[pmr->lt]));

            if (szLuck[0])
                szLuck[0] = g_ascii_toupper(szLuck[0]);
            pw = gtk_label_new(szLuck);
            g_free(szLuck);
            sc = gtk_widget_get_style_context(pw);
            gtk_style_context_add_class(sc, "gnubg-luck");
            gtk_style_context_add_class(sc, aszLuckClass[pmr->lt]);
            gtk_box_pack_start(GTK_BOX(pwLeft), pw, FALSE, FALSE, 0);
        }
        if (fOutputMWC && pci->nMatchTo)
            g_snprintf(sz, sizeof sz, "%+0.*f%%", fOutputDigits, 100.0f * (eq2mwc(pmr->rLuck, pci) - eq2mwc(0.0f, pci)));
        else
            g_snprintf(sz, sizeof sz, "%+0.*f", fOutputDigits, pmr->rLuck);
        pw = gtk_label_new(sz);
        gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-luckvalue");
        gtk_box_pack_start(GTK_BOX(pwLeft), pw, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(pwHead), pwLeft, FALSE, FALSE, 0);

    /* the move that was played */
    pw = gtk_label_new(_("Moved"));
    gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-moved");
    gtk_box_pack_start(GTK_BOX(pwRight), pw, FALSE, FALSE, 0);
    pw = gtk_label_new(FormatMove(szMove, msBoard(), pmr->n.anMove));
    gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-movedtext");
    gtk_box_pack_start(GTK_BOX(pwRight), pw, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(pwHead), pwRight, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(pwVbox), pwHead, FALSE, FALSE, 0);

    /* quality tags, side by side in one row: "Best move" + "Great move !" (or "Brilliant move !!"), or one mistake
     * tag; then the cube decision if it was a mistake ("Cube: minor mistake") */
    {
        GtkWidget *pwTags = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gboolean fAny = FALSE;

        if (mark >= 1) {
            if (mark == 2 || mark == 3)
                gtk_box_pack_start(GTK_BOX(pwTags), quality_tag(1), FALSE, FALSE, 0);
            gtk_box_pack_start(GTK_BOX(pwTags), quality_tag(mark), FALSE, FALSE, 0);
            fAny = TRUE;
        }
        if (GetDPEq(NULL, NULL, pci)) {
            int markCube = pmr->stCube == SKILL_DOUBTFUL ? 4 : pmr->stCube == SKILL_BAD ? 5 :
                pmr->stCube == SKILL_VERYBAD ? 6 : 0;

            if (markCube) {
                GtkWidget *pwTag = quality_tag(markCube);
                gchar *szWord = g_strdup(gtk_label_get_text(GTK_LABEL(pwTag)));
                gchar *szText;

                if (szWord[0])
                    szWord[0] = g_ascii_tolower(szWord[0]);
                szText = g_strdup_printf("%s: %s", _("Cube"), szWord);
                gtk_label_set_text(GTK_LABEL(pwTag), szText);
                g_free(szWord);
                g_free(szText);
                gtk_box_pack_start(GTK_BOX(pwTags), pwTag, FALSE, FALSE, 0);
                fAny = TRUE;
            }
        }
        if (fAny)
            gtk_box_pack_start(GTK_BOX(pwVbox), pwTags, FALSE, FALSE, 0);
        else
            gtk_widget_destroy(pwTags);
    }

    return pwVbox;
}

/* Header of the analysis card for a double, a take / pass or a resignation: the action in bold and, for a wrong cube
 * decision, the quality tag (Minor mistake / Mistake / Blunder).  A correct decision has no tag: the rows of the
 * card say "proper cube action" / "correct response". */
static GtkWidget *
CubeRecordHeader(const char *szTitle, skilltype st)
{
    GtkWidget *pwVbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *pw = gtk_label_new(szTitle);
    int mark = st == SKILL_DOUBTFUL ? 4 : st == SKILL_BAD ? 5 : st == SKILL_VERYBAD ? 6 : 0;

    gtk_widget_set_margin_start(pwVbox, 8);
    gtk_widget_set_margin_end(pwVbox, 8);
    gtk_widget_set_margin_top(pwVbox, 4);
    gtk_widget_set_margin_bottom(pwVbox, 4);
    gtk_style_context_add_class(gtk_widget_get_style_context(pw), "gnubg-recordtitle");
    gtk_widget_set_halign(pw, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(pwVbox), pw, FALSE, FALSE, 0);
    if (mark)
        gtk_box_pack_start(GTK_BOX(pwVbox), quality_tag(mark), FALSE, FALSE, 0);
    return pwVbox;
}
#endif

extern void
SetAnnotation(moverecord * pmr)
{    GtkWidget *pwParent = gtk_widget_get_parent(pwAnalysis), *pw = NULL;
    listOLD *pl;
    GtkWidget *pwCubeAnalysis = NULL;
    doubletype dt;
    taketype tt;
    cubeinfo ci;
    GtkTextBuffer *buffer;
    pwMoveAnalysis = NULL;

    /* Select the moverecord _after_ pmr.  FIXME this is very ugly! */
    pmrCurAnn = pmr;

    for (pl = plGame->plNext; pl != plGame; pl = pl->plNext)
        if (pl->p == pmr) {
            pmr = pl->plNext->p;
            break;
        }

    if (pl == plGame)
        pmr = NULL;

    pmrAnnotation = pmr;

    /* FIXME optimise by ignoring set if pmr is unchanged */

    if (pwAnalysis) {
        gtk_widget_destroy(pwAnalysis);
        pwAnalysis = NULL;
    }

    gtk_widget_set_sensitive(pwCommentary, pmr != NULL);
    fAutoCommentaryChange = TRUE;
    buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pwCommentary));
    gtk_text_buffer_set_text(buffer, "", -1);
    fAutoCommentaryChange = FALSE;

    if (pmr) {
        GtkWidget *pwBox;
#if !GTK_CHECK_VERSION(3,0,0)
        GtkWidget *pwAlign;
#endif
        GList *pl;

        char sz[64], *pch;
        int fMoveOld, fTurnOld;

        if (pmr->sz) {
            fAutoCommentaryChange = TRUE;
            gtk_text_buffer_set_text(buffer, pmr->sz, -1);
            fAutoCommentaryChange = FALSE;
        }

        switch (pmr->mt) {
        case MOVE_NORMAL:
            fMoveOld = ms.fMove;
            fTurnOld = ms.fTurn;

#if GTK_CHECK_VERSION(3,0,0)
            pwAnalysis = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
            pwBox = gtk_grid_new();
            gtk_grid_set_column_homogeneous(GTK_GRID(pwBox), TRUE);
            gtk_grid_set_row_homogeneous(GTK_GRID(pwBox), TRUE);
#else
            pwAnalysis = gtk_vbox_new(FALSE, 0);
            pwBox = gtk_table_new(2, 3, TRUE);
#endif
#if !GTK_CHECK_VERSION(3,0,0)
            box_append_compat(GTK_BOX(pwAnalysis), pwBox, FALSE, FALSE, 4);
#endif

            ms.fMove = ms.fTurn = pmr->fPlayer;

            /*
             * Skill and luck
             */

            /* Skill for cube */

            GetMatchStateCubeInfo(&ci, &ms);
            if (GetDPEq(NULL, NULL, &ci)) {
#if GTK_CHECK_VERSION(3,0,0)
                gtk_grid_attach(GTK_GRID(pwBox),
                                gtk_label_new(pmr->stCube == SKILL_NONE ? "" : _("Didn't double")), 0, 0, 1, 1);
                gtk_grid_attach(GTK_GRID(pwBox), cube_quality_tag(pmr->stCube), 0, 1, 1, 1);
            } else {
                /* Neeeded for proper layout of grid but not for table */
                gtk_grid_attach(GTK_GRID(pwBox), gtk_label_new(""), 0, 0, 1, 1);
#else
                gtk_table_attach_defaults(GTK_TABLE(pwBox),
                                          gtk_label_new(pmr->stCube == SKILL_NONE ? "" : _("Didn't double")), 0, 1, 0,
                                          1);
                gtk_table_attach_defaults(GTK_TABLE(pwBox), skill_label(pmr->stCube), 0, 1, 1, 2);
#endif
            }

            /* luck */

            pch = sz + sprintf(sz, _("Rolled %u%u"),
                                   MAX(pmr->anDice[0], pmr->anDice[1]),
                                   MIN(pmr->anDice[0], pmr->anDice[1]));

            if (pmr->rLuck != ERR_VAL) {
                if (fOutputMWC && ms.nMatchTo)
                    sprintf(pch, " (%+0.*f%%)", fOutputDigits, 100.0f * (eq2mwc(pmr->rLuck, &ci) - eq2mwc(0.0f, &ci)));
                else
                    sprintf(pch, " (%+0.*f)", fOutputDigits, pmr->rLuck);
            }
#if GTK_CHECK_VERSION(3,0,0)
            gtk_grid_attach(GTK_GRID(pwBox), gtk_label_new(sz), 1, 0, 1, 1);
            gtk_grid_attach(GTK_GRID(pwBox), luck_label(pmr->lt), 1, 1, 1, 1);
#else
            gtk_table_attach_defaults(GTK_TABLE(pwBox), gtk_label_new(sz), 1, 2, 0, 1);
            gtk_table_attach_defaults(GTK_TABLE(pwBox), luck_label(pmr->lt), 1, 2, 1, 2);
#endif
            /* chequer play skill */

            strcpy(sz, _("Moved "));
            FormatMove(sz + strlen(_("Moved ")), msBoard(), pmr->n.anMove);

#if GTK_CHECK_VERSION(3,0,0)
            gtk_grid_attach(GTK_GRID(pwBox), gtk_label_new(sz), 2, 0, 1, 1);

            gtk_grid_attach(GTK_GRID(pwBox), gtk_label_new(""), 2, 1, 1, 1);

            /* the old grid is not shown any more: the header of the card (dice, luck, the move played and the
             * quality tags) is built by AnalysisHeader */
            gtk_widget_destroy(pwBox);
            pwBox = NULL;
            box_append_compat(GTK_BOX(pwAnalysis), AnalysisHeader(pmr, &ci), FALSE, FALSE, 4);
#else
            gtk_table_attach_defaults(GTK_TABLE(pwBox), gtk_label_new(sz), 2, 3, 0, 1);

            gtk_table_attach_defaults(GTK_TABLE(pwBox),
                                      pmr->n.nGood ? good_move_label(pmr->n.nGood) : skill_label(pmr->n.stMove), 2, 3,
                                      1, 2);
#endif

            /* cube */

            pwCubeAnalysis = CreateCubeAnalysis(pmr, &ms, FALSE, -1, TRUE);


            /* move */

            if (pmr->ml.cMoves)
                pwMoveAnalysis = CreateMoveList(pmr, TRUE, FALSE, !IsPanelDocked(WINDOW_ANALYSIS), TRUE);

#if GTK_CHECK_VERSION(3,0,0)
            if (pwMoveAnalysis || pwCubeAnalysis) {
                /* analysis card: Checker / Cube tabs at the bottom, the analysis level as a button
                 * next to them (it shows / hides the evaluation tools) */
                pw = gtk_notebook_new();
                gtk_notebook_set_tab_pos(GTK_NOTEBOOK(pw), GTK_POS_BOTTOM);
                box_append_compat(GTK_BOX(pwAnalysis), pw, TRUE, TRUE, 0);
                if (IsPanelDocked(WINDOW_ANALYSIS))
                    gtk_widget_set_size_request(pw, 0, ANALYSIS_PANEL_HEIGHT);

                /* the page widgets, for the level menu (rollout, tools) */
                g_object_set_data(G_OBJECT(pw), "move-page", pwMoveAnalysis);
                g_object_set_data(G_OBJECT(pw), "cube-page", pwCubeAnalysis);

                if (pwMoveAnalysis)
                    gtk_notebook_append_page(GTK_NOTEBOOK(pw), pwMoveAnalysis, gtk_label_new(_("Checker")));
                if (pwCubeAnalysis) {
                    if (IsPanelDocked(WINDOW_ANALYSIS)) {
                        GtkWidget *pwCubeScroll = gtk_scrolled_window_new(NULL, NULL);

                        gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwCubeScroll),
                                                       GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
                        gtk_container_add(GTK_CONTAINER(pwCubeScroll), pwCubeAnalysis);
                        pwCubeAnalysis = pwCubeScroll;
                    }
                    gtk_notebook_append_page(GTK_NOTEBOOK(pw), pwCubeAnalysis, gtk_label_new(_("Cube")));
                }

                /* the analysis level, as a button at the right end of the tab strip; it opens the level menu */
                {
                    gchar *szLevel = AnalysisLevelText(pmr);
                    GtkWidget *pwLevel = gtk_button_new_with_label(szLevel);

                    g_free(szLevel);
                    gtk_style_context_add_class(gtk_widget_get_style_context(pwLevel), "gnubg-level-button");
                    gtk_widget_set_tooltip_text(pwLevel,
                                                _("The level this position was analysed at. "
                                                  "Click to analyse it again at another level."));
                    g_object_set_data(G_OBJECT(pw), "level-index", GINT_TO_POINTER(AnalysisLevelIndex(pmr) + 1));
                    g_signal_connect(pwLevel, "clicked", G_CALLBACK(LevelButtonClicked), pw);
                    gtk_notebook_set_action_widget(GTK_NOTEBOOK(pw), pwLevel, GTK_PACK_END);
                    gtk_widget_show(pwLevel);
                }
            }
#else
            if (pwMoveAnalysis && pwCubeAnalysis) {
                /* notebook with analysis */
                pw = gtk_notebook_new();

                box_append_compat(GTK_BOX(pwAnalysis), pw, TRUE, TRUE, 0);

                if (IsPanelDocked(WINDOW_ANALYSIS)) {
                    /* Fixed height (same as without tabs): the cube page is taller than the
                     * checker page, so it is scrolled instead of growing the panel. */
                    GtkWidget *pwCubeScroll = gtk_scrolled_window_new(NULL, NULL);
                    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwCubeScroll),
                                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
                    gtk_container_add(GTK_CONTAINER(pwCubeScroll), pwCubeAnalysis);
                    pwCubeAnalysis = pwCubeScroll;
                    gtk_widget_set_size_request(pw, 0, ANALYSIS_PANEL_HEIGHT);
                }

                gtk_notebook_append_page(GTK_NOTEBOOK(pw), pwCubeAnalysis, gtk_label_new(_("Cube decision")));

                gtk_notebook_append_page(GTK_NOTEBOOK(pw), pwMoveAnalysis, gtk_label_new(_("Checker play")));


            } else if (pwMoveAnalysis) {
                if (IsPanelDocked(WINDOW_ANALYSIS))
                    gtk_widget_set_size_request(GTK_WIDGET(pwMoveAnalysis), 0, ANALYSIS_PANEL_HEIGHT);

                box_append_compat(GTK_BOX(pwAnalysis), pwMoveAnalysis, TRUE, TRUE, 0);
            } else if (pwCubeAnalysis) {
                if (IsPanelDocked(WINDOW_ANALYSIS)) {
                    GtkWidget *pwCubeScroll = gtk_scrolled_window_new(NULL, NULL);
                    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwCubeScroll),
                                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
                    gtk_container_add(GTK_CONTAINER(pwCubeScroll), pwCubeAnalysis);
                    gtk_widget_set_size_request(pwCubeScroll, 0, ANALYSIS_PANEL_HEIGHT);
                    pwCubeAnalysis = pwCubeScroll;
                }
                box_append_compat(GTK_BOX(pwAnalysis), pwCubeAnalysis, TRUE, TRUE, 0);
            }
#endif

            if (!g_list_first(pl = gtk_container_get_children(GTK_CONTAINER(GTK_BOX(pwAnalysis))))) {
                gtk_widget_destroy(pwAnalysis);
                pwAnalysis = NULL;
                g_list_free(pl);
            }

            ms.fMove = fMoveOld;
            ms.fTurn = fTurnOld;
            break;

        case MOVE_DOUBLE:

            dt = DoubleType(ms.fDoubled, ms.fMove, ms.fTurn);

#if GTK_CHECK_VERSION(3,0,0)
            pwAnalysis = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
            pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
            pwAnalysis = gtk_vbox_new(FALSE, 0);
            pwBox = gtk_vbox_new(FALSE, 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
            gtk_widget_destroy(pwBox);
            box_append_compat(GTK_BOX(pwAnalysis), CubeRecordHeader(Q_(aszDoubleTypes[dt]), pmr->stCube), FALSE, FALSE, 0);
#else
            box_append_compat(GTK_BOX(pwBox), gtk_label_new(Q_(aszDoubleTypes[dt])), FALSE, FALSE, 2);
            box_append_compat(GTK_BOX(pwBox), skill_label(pmr->stCube), FALSE, FALSE, 2);
            box_append_compat(GTK_BOX(pwAnalysis), pwBox, FALSE, FALSE, 0);
#endif

            if (dt == DT_NORMAL || dt == DT_BEAVER) {

                if ((pw = CreateCubeAnalysis(pmr, &ms, TRUE, -1, TRUE)))
                    box_append_compat(GTK_BOX(pwAnalysis), pw, FALSE, FALSE, 0);

            } else
                box_append_compat(GTK_BOX(pwAnalysis),
                                  gtk_label_new(_("SHARK cannot "
                                                  "analyse neither beavers " "nor raccoons yet")), FALSE, FALSE, 0);
            break;

        case MOVE_TAKE:
        case MOVE_DROP:

            tt = (taketype) DoubleType(ms.fDoubled, ms.fMove, ms.fTurn);

#if GTK_CHECK_VERSION(3,0,0)
            pwAnalysis = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
            pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
            pwAnalysis = gtk_vbox_new(FALSE, 0);
            pwBox = gtk_vbox_new(FALSE, 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
            gtk_widget_destroy(pwBox);
            box_append_compat(GTK_BOX(pwAnalysis),
                              CubeRecordHeader(pmr->mt == MOVE_TAKE ? _("Take") : _("Pass"), pmr->stCube), FALSE, FALSE, 0);
#else
            box_append_compat(GTK_BOX(pwBox),
                              gtk_label_new(pmr->mt == MOVE_TAKE ? _("Take") : _("Drop")), FALSE, FALSE, 2);
            box_append_compat(GTK_BOX(pwBox), skill_label(pmr->stCube), FALSE, FALSE, 2);
            box_append_compat(GTK_BOX(pwAnalysis), pwBox, FALSE, FALSE, 0);
#endif

            if (tt <= TT_NORMAL) {
                if ((pw = CreateCubeAnalysis(pmr, &ms, -1, pmr->mt == MOVE_TAKE, TRUE)))
                    box_append_compat(GTK_BOX(pwAnalysis), pw, FALSE, FALSE, 0);
            } else
                box_append_compat(GTK_BOX(pwAnalysis),
                                  gtk_label_new(_("SHARK cannot "
                                                  "analyse neither beavers " "nor raccoons yet")), FALSE, FALSE, 0);

            break;

        case MOVE_RESIGN:
#if GTK_CHECK_VERSION(3,0,0)
            pwAnalysis = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
            pwAnalysis = gtk_vbox_new(FALSE, 0);
#endif

            /* equities for resign */

            if ((pw = ResignAnalysis(pmr->r.arResign, pmr->r.nResigned, &pmr->r.esResign)))
                box_append_compat(GTK_BOX(pwAnalysis), pw, FALSE, FALSE, 0);

            /* skill for resignation */

#if GTK_CHECK_VERSION(3,0,0)
            {
                /* a resignation is final at once: one line, kind and points; no "accept" any more */
                static const char *const aszKind[3] = { N_("Resign game"), N_("Resign gammon"), N_("Resign backgammon") };
                int nKind = CLAMP(pmr->r.nResigned, 1, 3);
                int nPoints = ms.nCube * nKind;
                gchar *szResign = g_strdup_printf(ngettext("%s (%d point)", "%s (%d points)", nPoints),
                                                  gettext(aszKind[nKind - 1]), nPoints);
                GtkWidget *pwResignHead = CubeRecordHeader(szResign, SKILL_NONE);

                g_free(szResign);
                box_append_compat(GTK_BOX(pwAnalysis), pwResignHead, FALSE, FALSE, 0);
                gtk_box_reorder_child(GTK_BOX(pwAnalysis), pwResignHead, 0);
            }
#else
            pwBox = gtk_hbox_new(FALSE, 0);
            pwAlign = gtk_alignment_new(0.5f, 0.5f, 0.0f, 0.0f);
            gtk_container_add(GTK_CONTAINER(pwAlign), pwBox);
            box_append_compat(GTK_BOX(pwBox), gtk_label_new(_("Resign")), FALSE, FALSE, 2);
            box_append_compat(GTK_BOX(pwAnalysis), pwAlign, FALSE, FALSE, 0);
#endif

            /* skill for accept */

#if GTK_CHECK_VERSION(3,0,0)
#else
            pwBox = gtk_hbox_new(FALSE, 0);
            pwAlign = gtk_alignment_new(0.5f, 0.5f, 0.0f, 0.0f);
            gtk_container_add(GTK_CONTAINER(pwAlign), pwBox);
            box_append_compat(GTK_BOX(pwBox), gtk_label_new(_("Accept")), FALSE, FALSE, 2);
            box_append_compat(GTK_BOX(pwAnalysis), pwAlign, FALSE, FALSE, 0);
#endif

            break;

        default:
            break;
        }
    }

    if (!pwAnalysis)
        pwAnalysis = gtk_label_new(_("No analysis available."));

    /* The cube analysis widgets have vexpand set; GTK propagates that to all parents, so the
     * docked analysis area would share the free space with the game list and grow (the list
     * shrinks, blank gaps appear). Switch the propagation off explicitly. */
    if (IsPanelDocked(WINDOW_ANALYSIS)) {
        gtk_widget_set_vexpand(pwAnalysis, FALSE);
        /* every card (checker play, double, take / pass, resign, "no analysis") has the same height, so the game
         * list above it keeps its size while the moves are stepped through */
        gtk_widget_set_size_request(pwAnalysis, -1, ANALYSIS_CARD_HEIGHT);
    }

    if (!IsPanelDocked(WINDOW_ANALYSIS))
        gtk_paned_pack1(GTK_PANED(pwParent), pwAnalysis, TRUE, FALSE);
    else
        box_append_compat(GTK_BOX(pwParent), pwAnalysis, TRUE, TRUE, 0);

    gtk_widget_show_all(pwAnalysis);
    /* the new card may have changed the height of the game list: make sure the current move is still in view */
    g_timeout_add(80, ScrollListIdle, NULL);


    if (pmr && pmr->mt == MOVE_NORMAL && pwMoveAnalysis && pwCubeAnalysis) {

#if GTK_CHECK_VERSION(3,0,0)
        /* pages: 0 = Checker, 1 = Cube */
        gtk_notebook_set_current_page(GTK_NOTEBOOK(pw), badSkill(pmr->stCube) ? 1 : 0);
#else
        if (badSkill(pmr->stCube))
            gtk_notebook_set_current_page(GTK_NOTEBOOK(pw), 0);
        else
            gtk_notebook_set_current_page(GTK_NOTEBOOK(pw), 1);
#endif

    }
}

extern void
GTKSaveSettings(void)
{

    char *sz = g_build_filename(szHomeDirectory, "gnubgmenurc", NULL);
    gtk_accel_map_save(sz);
    g_free(sz);
}

static gboolean
main_delete(GtkWidget * UNUSED(pw))
{

    getWindowGeometry(WINDOW_MAIN);

    PromptForExit();

    return TRUE;
}

/* The brain-damaged gtk_statusbar_pop interface doesn't return a value,
 * so we have to use a signal to see if anything was actually popped. */
static int fFinishedPopping;

static void
TextPopped(GtkWidget * UNUSED(pw), guint UNUSED(id), gchar * text, void *UNUSED(p))
{

    if (!text)
        fFinishedPopping = TRUE;
}

/* The right panel (game record + analysis) is never wider than this: a width saved long ago (797 pixels) made the
 * board shrink to a small picture as soon as the panel was opened. */
#define MAX_PANEL_WIDTH 580

extern int
GetPanelSize(void)
{
    if (fX && gtk_widget_get_realized(hpaned)) {
        int pos = gtk_paned_get_position(GTK_PANED(hpaned));
        GtkAllocation allocation;
        gtk_widget_get_allocation(hpaned, &allocation);
        return MIN(allocation.width - pos, MAX_PANEL_WIDTH);
    } else
        return panelSize;
}

static int
ClampPanelSize(int size, int paned_width)
{
    return CLAMP(size, 0, MIN((int)(paned_width * .8), MAX_PANEL_WIDTH));
}

extern void
SetPanelWidth(int size)
{
    panelSize = size;

    if (gtk_widget_get_realized(hpaned)) {
        GtkAllocation allocation;
        gtk_widget_get_allocation(hpaned, &allocation);
        panelSize = ClampPanelSize(panelSize, allocation.width);
    }
}

/**
 * panelSize is the desired width of the right-hand panel.
 *
 * GtkPaned position is the divider's position with respect to the
 * left-hand board area.
 */
static gboolean
ApplyPanelWidth(gpointer UNUSED(data))
{
    apply_panel_width_idle = 0;

    if (gtk_widget_get_visible(hpaned) && gtk_widget_get_realized(hpaned)) {
        GtkAllocation allocation;
        int size;

        gtk_widget_get_allocation(hpaned, &allocation);
        size = ClampPanelSize(panelSize, allocation.width);

        gtk_paned_set_position(GTK_PANED(hpaned), allocation.width - size);
    }

    return G_SOURCE_REMOVE;
}

static void
QueueApplyPanelWidth(void)
{
    if (!apply_panel_width_idle && hpaned)
        apply_panel_width_idle = g_idle_add(ApplyPanelWidth, NULL);
}

extern void
SwapBoardToPanel(int ToPanel, int updateEvents)
{                               /* Show/Hide panel on right of screen */
    if (ToPanel) {
#if GTK_CHECK_VERSION(3,0,0)
        g_object_ref(pwEventBox);
        gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(GTK_WIDGET(pwEventBox))), GTK_WIDGET(pwEventBox));
        gtk_container_add(GTK_CONTAINER(pwPanelGameBox), GTK_WIDGET(pwEventBox));
        g_object_unref(pwEventBox);
#else
        gtk_widget_reparent(pwEventBox, pwPanelGameBox);
#endif
        gtk_widget_show(hpaned);
        if (updateEvents)
            ProcessEvents();
        gtk_widget_hide(pwGameBox);

        QueueApplyPanelWidth();
    } else {
        /* Need to hide these, as handle box seems to be buggy and gets confused */
        gtk_widget_hide(gtk_widget_get_parent(pwMenuBar));
        if (fToolbarShowing)
            gtk_widget_hide(gtk_widget_get_parent(pwToolbar));

#if GTK_CHECK_VERSION(3,0,0)
        g_object_ref(pwEventBox);
        gtk_container_remove(GTK_CONTAINER(gtk_widget_get_parent(GTK_WIDGET(pwEventBox))), GTK_WIDGET(pwEventBox));
        gtk_container_add(GTK_CONTAINER(pwGameBox), GTK_WIDGET(pwEventBox));
        g_object_unref(pwEventBox);
#else
        gtk_widget_reparent(pwEventBox, pwGameBox);
#endif

        gtk_widget_show(pwGameBox);
        if (updateEvents)
            ProcessEvents();
        if (gtk_widget_get_visible(hpaned)) {
            panelSize = GetPanelSize();
            gtk_widget_hide(hpaned);
        }
        gtk_widget_show(gtk_widget_get_parent(pwMenuBar));
        if (fToolbarShowing)
            gtk_widget_show(gtk_widget_get_parent(pwToolbar));
    }
}

#if ! GTK_CHECK_VERSION(3,0,0)
static void
MainSize(GtkWidget * pw, GtkRequisition * preq, gpointer p)
{

    /* Give the main window a size big enough that the board widget gets
     * board_size=4, if it will fit on the screen. */

    int width;

    if (gtk_widget_get_realized(pw))
        g_signal_handlers_disconnect_by_func(G_OBJECT(pw), (gpointer) G_CALLBACK(MainSize), p);

    else if (!SetMainWindowSize())
        gtk_window_set_default_size(GTK_WINDOW(pw),
                                    MAX(480, preq->width), MIN(preq->height + 79 * 3, gdk_screen_height() - 20));
    width = GetPanelWidth(WINDOW_MAIN);
    if (width)
        gtk_paned_set_position(GTK_PANED(hpaned), width - panelSize);
    else
        gtk_paned_set_position(GTK_PANED(hpaned), preq->width - panelSize);
}
#endif

static void
ToolbarStyle(guint UNUSED(iType), guint UNUSED(iActionID), GtkRadioAction * action, GtkRadioAction * UNUSED(alt),
             gpointer UNUSED(user_data))
{
    guint actionID = gtk_radio_action_get_current_value(GTK_RADIO_ACTION(action));
    /* If radio button has been selected set style */
    SetToolbarStyle(actionID - VIEW_TOOLBAR_ICONSONLY);
}

static GtkClipboard *clipboard = NULL;

static void
PasteIDs(void)
{
    char *text = gtk_clipboard_wait_for_text(clipboard);
    int editing = ToolbarIsEditing(pwToolbar);
    char *sz;

    if (!text)
        return;

    if (editing)
        ToolbarEditStop(FALSE); /* pasting replaces the position: leave the editor (it is not re-entered) */

    sz = g_strdup_printf("set gnubgid %s", text);
    g_free(text);

    /* keep the player names (e.g. the bot the user chose): pasting an ID only sets a position / match state */
    char szKeep0[MAX_NAME_LEN], szKeep1[MAX_NAME_LEN];
    g_strlcpy(szKeep0, ap[0].szName, sizeof(szKeep0));
    g_strlcpy(szKeep1, ap[1].szName, sizeof(szKeep1));

    UserCommand(sz);
    g_free(sz);

    g_strlcpy(ap[0].szName, szKeep0, sizeof(ap[0].szName));
    g_strlcpy(ap[1].szName, szKeep1, sizeof(ap[1].szName));

#if USE_GTK
    if (fX)
        GTKSet(ap);
#endif                          /* USE_GTK */
}

extern void
GTKTextToClipboard(const char *text)
{
    gtk_clipboard_set_text(clipboard, text, -1);
}

static gboolean
configure_event(GtkWidget * UNUSED(widget), GdkEventConfigure * UNUSED(eCon), void *UNUSED(null))
{                               /* Maintain panel size */
    if (DockedPanelsShowing())
        QueueApplyPanelWidth();

    return FALSE;
}

static void
NewClicked(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    GTKNew();
}

static void
CopyAsGOL(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{

    UserCommand("export position bgo2clipboard");

}

static void
CopyIDs(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{                               /* Copy the position and match ids to the clipboard */
    char buffer[L_MATCHID + 1 + L_POSITIONID + 1];

    if (ms.gs == GAME_NONE) {
        output(_("No game in progress."));
        outputx();
        return;
    }

    sprintf(buffer, "%s:%s", PositionID(msBoard()), MatchIDFromMatchState(&ms));

    GTKTextToClipboard(buffer);

    gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput, _("Position and Match IDs copied to the clipboard"));
}

static void
CopyMatchID(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{                               /* Copy the position and match ids to the clipboard */
    gchar *sz;

    if (ms.gs == GAME_NONE) {
        output(_("No game in progress."));
        outputx();
        return;
    }

    sz = g_strdup_printf("%s %s", _("Match ID:"), MatchIDFromMatchState(&ms));

    GTKTextToClipboard(sz);

    g_free(sz);

    gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput, _("Match ID copied to the clipboard"));
}

static void
CopyPositionID(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{                               /* Copy the position and match ids to the clipboard */
    gchar *sz;

    if (ms.gs == GAME_NONE) {
        output(_("No game in progress."));
        outputx();
        return;
    }

    sz = g_strdup_printf("%s %s", _("Position ID:"), PositionID(msBoard()));

    GTKTextToClipboard(sz);

    g_free(sz);

    gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput, _("Position ID copied to the clipboard"));
}

static void
TogglePanel(guint UNUSED(iType), guint iActionID, GtkToggleAction * action, GtkToggleAction * UNUSED(alt),
            gpointer UNUSED(user_data))
{
    int f;
    gnubgwindow panel = WINDOW_MAIN;

    f = gtk_toggle_action_get_active(action);
    switch (iActionID) {
    case TOGGLE_ANALYSIS:
        panel = WINDOW_ANALYSIS;
        break;
    case TOGGLE_COMMENTARY:
        panel = WINDOW_ANNOTATION;
        break;
    case TOGGLE_GAMELIST:
        panel = WINDOW_GAME;
        break;
    case TOGGLE_MESSAGE:
        panel = WINDOW_MESSAGE;
        break;
    case TOGGLE_THEORY:
        panel = WINDOW_THEORY;
        break;
    case TOGGLE_COMMAND:
        panel = WINDOW_COMMAND;
        break;
    default:
        g_assert_not_reached();
    }
    if (f)
        PanelShow(panel);
    else
        PanelHide(panel);

    /* Resize screen */
    SetMainWindowSize();
}

/* Undo as the player uses it (toolbar button, Ctrl+Z, the Undo button on the board): all the checker moves of the
 * move being made at once, or only the last one, as set in Settings > Game (set gui undostep) */
extern void
GTKUndoUser(void)
{
    BoardData *bd = BOARD(pwBoard)->board_data;

    if (board_edit_active()) {  /* editing a position: Undo takes back the last edit */
        if (bd->drag_point < 0)
            board_edit_undo();
        return;
    }
    if (fGUIUndoStep) {
        if (bd->drag_point >= 0) {      /* a checker in the hand: just put it back */
            GdkEventButton dummyEvent;
            dummyEvent.x = dummyEvent.y = 0;
            board_button_release(pwBoard, &dummyEvent, bd);
            return;
        }
        if (board_undo_step(bd))
            return;
    }
    GTKUndo();
}

extern void
GTKUndo(void)
{
    BoardData *bd = BOARD(pwBoard)->board_data;

    if (bd->drag_point >= 0) {  /* Drop piece */
        GdkEventButton dummyEvent;
        dummyEvent.x = dummyEvent.y = 0;
        board_button_release(pwBoard, &dummyEvent, bd);
    }

    ShowBoard();
}

#if defined(USE_BOARD3D)
extern void
SetSwitchModeMenuText(void)
{                               /* Update menu text */
    BoardData *bd = BOARD(pwBoard)->board_data;
    GtkWidget *pMenuItem = gtk_ui_manager_get_widget(puim,
                                                     "/MainMenu/ViewMenu/SwitchMode");
    char *text;
    if (display_is_2d(bd->rd))
        text = _("Switch to 3D view");
    else
        text = _("Switch to 2D view");
    gtk_label_set_text(GTK_LABEL(gtk_bin_get_child(GTK_BIN(pMenuItem))), text);
    gtk_widget_set_sensitive(pMenuItem, widget3dValid);
}

static void
SwitchDisplayMode(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    BoardData3d *bd3d = bd->bd3d;
    renderdata *prd = bd->rd;

    if (display_is_2d(prd)) {
        prd->fDisplayType = DT_3D;

        /* Reset 3d settings */
        UpdateShadows(bd->bd3d);
        if (bd->diceShown == DICE_ON_BOARD)
            setDicePos(bd, bd3d);       /* Make sure dice appear ok */

        /* Needed for 2d dice+chequer widgets */
        board_free_pixmaps(bd);
        board_create_pixmaps(pwBoard, bd);
    } else {
        prd->fDisplayType = DT_2D;
        /* Make sure 2d pixmaps are correct */
        board_free_pixmaps(bd);
        board_create_pixmaps(pwBoard, bd);
        /* Make sure dice are visible if rolled */
        if (bd->diceShown == DICE_ON_BOARD && bd->x_dice[0] <= 0)
            RollDice2d(bd);
    }

    DisplayCorrectBoardType(bd, bd3d, prd);
    SetSwitchModeMenuText();
    /* Make sure chequers correct below board */
    gtk_widget_queue_draw(bd->table);
}

#endif

static void
ToggleShowingIDs(GtkToggleAction * action, gpointer UNUSED(user_data))
{
    int newValue = gtk_toggle_action_get_active(action);
    char *sz = g_strdup_printf("set gui showids %s", newValue ? "on" : "off");
    UserCommand(sz);
    g_free(sz);
    UserCommand("save settings");
}

int fToolbarShowing = TRUE;

extern void
ShowToolbar(void)
{
    GtkWidget *pwHandle = gtk_widget_get_parent(pwToolbar);
    gtk_widget_show(pwToolbar);
    gtk_widget_show(pwHandle);

    gtk_widget_show((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/HideToolBar")));
    gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/ShowToolBar")));
    gtk_widget_set_sensitive((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/IconsOnly")), TRUE);
    gtk_widget_set_sensitive((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/TextOnly")), TRUE);
    gtk_widget_set_sensitive((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/Both")), TRUE);

    fToolbarShowing = TRUE;
    UserCommand("save settings");
}

extern void
HideToolbar(void)
{
    GtkWidget *pwHandle = gtk_widget_get_parent(pwToolbar);
    gtk_widget_hide(pwToolbar);
    gtk_widget_hide(pwHandle);

    gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/HideToolBar")));
    gtk_widget_show((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/ShowToolBar")));
    gtk_widget_set_sensitive((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/IconsOnly")), FALSE);
    gtk_widget_set_sensitive((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/TextOnly")), FALSE);
    gtk_widget_set_sensitive((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/Both")), FALSE);

    fToolbarShowing = FALSE;
    UserCommand("save settings");
}

static gboolean
EndFullScreen(GtkWidget * UNUSED(widget), GdkEventKey * event, gpointer UNUSED(user_data))
{
    short k = (short) event->keyval;

    if (k == KEY_ESCAPE)
        FullScreenMode(FALSE);

    return FALSE;
}

static void
SetFullscreenWindowSettings(int panels, int ids, int maxed)
{
    showingPanels = panels;
    showingIDs = ids;
    maximised = maxed;
}

/* Full screen: the whole window, with everything in it (left menu, toolbar, panels), covers the screen.  F11, Esc and the
 * switch in Settings > Appearance.  (The old version hid the toolbar and the panels and did not bring them back.) */
static void
DoFullScreenMode(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    static gulong id;
    GtkWindow *ptl = GTK_WINDOW(pwMain);

    fFullScreen = gtk_check_menu_item_get_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim,
                                                                                               "/MainMenu/ViewMenu/FullScreen")));
    if (fFullScreen) {
        id = g_signal_connect(G_OBJECT(ptl), "key-press-event", G_CALLBACK(EndFullScreen), 0);
        gtk_window_fullscreen(ptl);
    } else {
        if (id && g_signal_handler_is_connected(G_OBJECT(ptl), id))
            g_signal_handler_disconnect(G_OBJECT(ptl), id);
        id = 0;
        gtk_window_unfullscreen(ptl);
    }
}
extern void
FullScreenMode(int state)
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    GtkWidget *pw = gtk_ui_manager_get_widget(puim,
                                              "/MainMenu/ViewMenu/FullScreen");

    if (gtk_widget_get_realized(bd->table))
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(pw), state);
}

void
GetFullscreenWindowSettings(int *panels, int *ids, int *maxed)
{
    *panels = showingPanels;
    *ids = showingIDs;
    *maxed = maximised;
}

static void
FinishMove(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{

    int anMove[8];
    char sz[FORMATEDMOVESIZE];

    if (!GTKGetMove(anMove))
        /* no valid move */
        return;

    UserCommand(FormatMove(sz, msBoard(), anMove));

}


typedef struct {
    evalcontext *pec;
    movefilter *pmf;
    GtkWidget *pwCubeful, *pwUsePrune, *pwDeterministic;
    GtkAdjustment *padjPlies, *padjNoise;
    int *pfOK;
    GtkWidget *pwOptionMenu;
    int fMoveFilter;
    GtkWidget *pwMoveFilter;
    unsigned int nAdaptive;     /* adaptive level of the selected predefined setting (not an own widget) */
    GtkWidget *pwPlies;         /* the plies spin button: the plies of an adaptive level are fixed (2) */
    int fPlus;                  /* the analysis-only levels are offered */
} evalwidget;

static void
EvalGetValues(evalcontext * pec, evalwidget * pew)
{

    pec->nAdaptive = pew->nAdaptive;
    pec->nPlies = (unsigned int) gtk_adjustment_get_value(pew->padjPlies);
    pec->fCubeful = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pew->pwCubeful));

    pec->fUsePrune = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pew->pwUsePrune));

    pec->rNoise = (float) gtk_adjustment_get_value(pew->padjNoise);
    pec->fDeterministic = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pew->pwDeterministic));
}


static void
EvalChanged(GtkWidget * UNUSED(pw), evalwidget * pew)
{
    evalcontext ecCurrent;
    int fFound = FALSE;

    EvalGetValues(&ecCurrent, pew);

    /* update predefined settings menu */

    for (int i = 0; i < NUM_SETTINGS; i++) {

        int fEval, fMoveFilter;

        if (SettingToCombo(i, pew->fPlus, SETTINGS_0PLY) < 0)
            continue;           /* not offered here */

        fEval = !cmp_evalcontext(&aecSettings[i], &ecCurrent);
        fMoveFilter = !aecSettings[i].nPlies || aiSettingsMoveFilter[i] < 0 ||
            (!pew->fMoveFilter || equal_movefilters((movefilter(*)[MAX_FILTER_PLIES]) pew->pmf,
                                                    aaamfMoveFilterSettings[aiSettingsMoveFilter[i]]));

        if (fEval && fMoveFilter) {

            /* current settings equal to a predefined setting */

            gtk_combo_box_set_active(GTK_COMBO_BOX(pew->pwOptionMenu), SettingToCombo(i, pew->fPlus, SETTINGS_0PLY));
            fFound = TRUE;
            break;

        }

    }


    /* user defined setting */

    if (!fFound)
        gtk_combo_box_set_active(GTK_COMBO_BOX(pew->pwOptionMenu), ComboCount(pew->fPlus, SETTINGS_0PLY));


    if (pew->fMoveFilter)
        gtk_widget_set_sensitive(GTK_WIDGET(pew->pwMoveFilter), ecCurrent.nPlies);

}


static void
EvalNoiseValueChanged(GtkAdjustment * padj, evalwidget * pew)
{

    gtk_widget_set_sensitive(pew->pwDeterministic, gtk_adjustment_get_value(padj) != 0.0);

    EvalChanged(NULL, pew);

}

static void
EvalPliesValueChanged(GtkAdjustment * padj, evalwidget * pew)
{
    gtk_widget_set_sensitive(pew->pwUsePrune, gtk_adjustment_get_value(padj) > 0);
    EvalChanged(NULL, pew);

}

static void
SettingsMenuActivate(GtkComboBox * box, evalwidget * pew)
{

    evalcontext *pec;
    int iSelected;


    iSelected = gtk_combo_box_get_active(box);
    if (iSelected < 0 || iSelected >= ComboCount(pew->fPlus, SETTINGS_0PLY))
        return;                 /* user defined */
    iSelected = ComboToSetting(iSelected, pew->fPlus, SETTINGS_0PLY);

    /* set all widgets to predefined values */

    pec = &aecSettings[iSelected];

    pew->nAdaptive = pec->nAdaptive;
    if (pew->pwPlies)
        gtk_widget_set_sensitive(pew->pwPlies, pew->nAdaptive == ADAPTIVE_NONE);
    gtk_adjustment_set_value(pew->padjPlies, pec->nPlies);
    gtk_adjustment_set_value(pew->padjNoise, pec->rNoise);

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pew->pwUsePrune), pec->fUsePrune);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pew->pwCubeful), pec->fCubeful);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pew->pwDeterministic), pec->fDeterministic);

    if (pew->fMoveFilter)
        MoveFilterSetPredefined(pew->pwMoveFilter, aiSettingsMoveFilter[iSelected]);

}

/*
 * Create widget for displaying evaluation settings
 *
 */

static GtkWidget *
EvalWidget(evalcontext * pec, movefilter * pmf, int *pfOK, const int fMoveFilter, const int fPlus)
{

    evalwidget *pew;
    GtkWidget *pwEval, *pw;

    GtkWidget *pwFrame, *pwFrame2;
    GtkWidget *pw2, *pw3;


    GtkWidget *pwev;
    int i;

    if (pfOK)
        *pfOK = FALSE;

#if GTK_CHECK_VERSION(3,0,0)
    pwEval = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwEval = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwEval), 8);

    pew = g_malloc(sizeof *pew);
    pew->nAdaptive = pec->nAdaptive;
    pew->pwPlies = NULL;
    pew->fPlus = fPlus;

    /*
     * Frame with prefined settings
     */

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_container_add(GTK_CONTAINER(pwEval), pwev);

    pwFrame = gtk_frame_new(_("Predefined settings"));
    gtk_container_add(GTK_CONTAINER(pwev), pwFrame);

#if GTK_CHECK_VERSION(3,0,0)
    pw2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
#else
    pw2 = gtk_vbox_new(FALSE, 8);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), pw2);
    gtk_container_set_border_width(GTK_CONTAINER(pw2), 8);

    /* option menu with selection of predefined settings */

    gtk_container_add(GTK_CONTAINER(pw2), gtk_label_new(_("Select a predefined setting:")));

    gtk_widget_set_tooltip_text(pwev,
                                _("Select a predefined setting, ranging from " "beginner's play to the 4ply setting."));

    pew->pwOptionMenu = gtk_combo_box_text_new();

    for (i = 0; i < NUM_SETTINGS; i++)
        if (SettingToCombo(i, fPlus, SETTINGS_0PLY) >= 0)
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pew->pwOptionMenu), Q_(aszSettings[i]));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pew->pwOptionMenu), _("user defined"));
    g_signal_connect(G_OBJECT(pew->pwOptionMenu), "changed", G_CALLBACK(SettingsMenuActivate), pew);
    gtk_container_add(GTK_CONTAINER(pw2), pew->pwOptionMenu);



    /*
     * Frame with user settings
     */

    pwFrame = gtk_frame_new(_("User defined settings"));
    gtk_container_add(GTK_CONTAINER(pwEval), pwFrame);

#if GTK_CHECK_VERSION(3,0,0)
    pw2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
#else
    pw2 = gtk_vbox_new(FALSE, 8);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pw2), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), pw2);

    /* lookahead */

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_container_add(GTK_CONTAINER(pw2), pwev);

    gtk_widget_set_tooltip_text(pwev,
                                _("Specify how many rolls SHARK should "
                                  "lookahead. Each ply costs approximately a factor "
                                  "of 21 in computational time. Also note that "
                                  "2-ply is equivalent to Snowie and XG's 3-ply setting."));

    pwFrame2 = gtk_frame_new(_("Lookahead"));
    gtk_container_add(GTK_CONTAINER(pwev), pwFrame2);

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame2), pw);

    pew->padjPlies = GTK_ADJUSTMENT(gtk_adjustment_new(pec->nPlies, 0, 7, 1, 1, 0));
    gtk_container_add(GTK_CONTAINER(pw), gtk_label_new(_("Plies:")));
    pew->pwPlies = gtk_spin_button_new(pew->padjPlies, 1, 0);
    gtk_container_add(GTK_CONTAINER(pw), pew->pwPlies);
    gtk_widget_set_sensitive(pew->pwPlies, pew->nAdaptive == ADAPTIVE_NONE);

    /* Use pruning neural nets */

    pwFrame2 = gtk_frame_new(_("Pruning neural nets"));
    gtk_container_add(GTK_CONTAINER(pw2), pwFrame2);

    gtk_container_add(GTK_CONTAINER(pwFrame2),
                      pew->pwUsePrune = gtk_check_button_new_with_label(_("Use neural net pruning")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pew->pwUsePrune), pec->fUsePrune);

    gtk_widget_set_tooltip_text(pew->pwUsePrune,
                                _("Instruct SHARK to use a set of neural networks "
                                  "just to prune away move candidates within a deeper ply search. "
                                  "This increases the speed considerably at a negligible cost in playing strength. "
                                  "It is recommended to enable this option."));

    /* cubeful */

    pwFrame2 = gtk_frame_new(_("Cubeful evaluations"));
    gtk_container_add(GTK_CONTAINER(pw2), pwFrame2);

    gtk_container_add(GTK_CONTAINER(pwFrame2),
                      pew->pwCubeful = gtk_check_button_new_with_label(_("Cubeful checker evaluation")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pew->pwCubeful), pec->fCubeful);

    if (fMoveFilter)
        /* checker play */
        gtk_widget_set_tooltip_text(pew->pwCubeful,
                                    _("Instruct SHARK to use cubeful "
                                      "evaluations, i.e., include the value of "
                                      "cube ownership in the evaluations. It is "
                                      "recommended to enable this option."));
    else
        /* checker play */
        gtk_widget_set_tooltip_text(pew->pwCubeful,
                                    _("SHARK will always perform "
                                      "cubeful evaluations for cube decisions. "
                                      "Disabling this option will make SHARK "
                                      "use cubeless evaluations in the interval nodes "
                                      "of higher ply evaluations. It is recommended " "to enable this option."));

    /* noise */

    pwev = gtk_event_box_new();
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
    gtk_container_add(GTK_CONTAINER(pw2), pwev);

    gtk_widget_set_tooltip_text(pwev,
                                _("You can use this option to introduce noise "
                                  "or errors in the evaluations. This is useful for "
                                  "introducing levels below 0-ply. The weaker levels "
                                  "(beginner to advanced) use this technique. "
                                  "The introduced noise can be "
                                  "deterministic, i.e., always the same noise for "
                                  "the same position, or it can be random."));

    pwFrame2 = gtk_frame_new(_("Noise"));
    gtk_container_add(GTK_CONTAINER(pwev), pwFrame2);

#if GTK_CHECK_VERSION(3,0,0)
    pw3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pw3 = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame2), pw3);


    pew->padjNoise = GTK_ADJUSTMENT(gtk_adjustment_new(pec->rNoise, 0, 1, 0.001, 0.001, 0.0));
#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pw3), pw);
    gtk_container_add(GTK_CONTAINER(pw), gtk_label_new(_("Noise:")));
    gtk_container_add(GTK_CONTAINER(pw), gtk_spin_button_new(pew->padjNoise, 0.001, 3));

    gtk_container_add(GTK_CONTAINER(pw3),
                      pew->pwDeterministic = gtk_check_button_new_with_label(_("Deterministic noise")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pew->pwDeterministic), pec->fDeterministic);

    /* misc data */

    pew->fMoveFilter = fMoveFilter;
    pew->pec = pec;
    pew->pmf = pmf;
    pew->pfOK = pfOK;

    /* move filter */

    if (fMoveFilter) {

        pew->pwMoveFilter = MoveFilterWidget(pmf, pfOK, G_CALLBACK(EvalChanged), pew);

        pwev = gtk_event_box_new();
        gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwev), FALSE);
        gtk_container_add(GTK_CONTAINER(pwEval), pwev);
        gtk_container_add(GTK_CONTAINER(pwev), pew->pwMoveFilter);

        gtk_widget_set_tooltip_text(pwev,
                                    _("SHARK will evaluate all moves at "
                                      "0-ply. The move filter controls how many "
                                      "moves will be evaluated at higher plies. "
                                      "A \"smaller\" filter will be faster, but "
                                      "SHARK may not find the best move. "
                                      "Power users may set up their own filters "
                                      "by clicking on the [Modify] button."));

    } else
        pew->pwMoveFilter = NULL;

    /* setup signals */

    g_signal_connect(G_OBJECT(pew->padjPlies), "value-changed", G_CALLBACK(EvalPliesValueChanged), pew);
    EvalPliesValueChanged(pew->padjPlies, pew);

    g_signal_connect(G_OBJECT(pew->padjNoise), "value-changed", G_CALLBACK(EvalNoiseValueChanged), pew);
    EvalNoiseValueChanged(pew->padjNoise, pew);

    g_signal_connect(G_OBJECT(pew->pwDeterministic), "toggled", G_CALLBACK(EvalChanged), pew);

    g_signal_connect(G_OBJECT(pew->pwCubeful), "toggled", G_CALLBACK(EvalChanged), pew);

    g_signal_connect(G_OBJECT(pew->pwUsePrune), "toggled", G_CALLBACK(EvalChanged), pew);

    g_object_set_data_full(G_OBJECT(pwEval), "user_data", pew, g_free);

    return pwEval;
}

static void
EvalOK(GtkWidget * pw, void *p)
{

    GtkWidget *pwEval = GTK_WIDGET(p);
    evalwidget *pew = g_object_get_data(G_OBJECT(pwEval), "user_data");

    if (pew->pfOK)
        *pew->pfOK = TRUE;

    EvalGetValues(pew->pec, pew);

    if (pew->pfOK)
        gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
SetEvalCommands(const char *szPrefix, evalcontext * pec, evalcontext * pecOrig)
{

    char sz[256];

    outputpostpone();

    if (pec->nPlies != pecOrig->nPlies) {
        sprintf(sz, "%s plies %u", szPrefix, pec->nPlies);
        UserCommand(sz);
    }

    if (pec->nAdaptive != pecOrig->nAdaptive) {
        sprintf(sz, "%s adaptive %u", szPrefix, (unsigned int) pec->nAdaptive);
        UserCommand(sz);
    }

    if (pec->fUsePrune != pecOrig->fUsePrune) {
        sprintf(sz, "%s prune %s", szPrefix, pec->fUsePrune ? "on" : "off");
        UserCommand(sz);
    }

    if (pec->fCubeful != pecOrig->fCubeful) {
        sprintf(sz, "%s cubeful %s", szPrefix, pec->fCubeful ? "on" : "off");
        UserCommand(sz);
    }

    if (pec->rNoise != pecOrig->rNoise) {
        gchar buf[G_ASCII_DTOSTR_BUF_SIZE];
        sprintf(sz, "%s noise %s", szPrefix, g_ascii_formatd(buf, G_ASCII_DTOSTR_BUF_SIZE, "%.3f", pec->rNoise));
        UserCommand(sz);
    }

    if (pec->fDeterministic != pecOrig->fDeterministic) {
        sprintf(sz, "%s deterministic %s", szPrefix, pec->fDeterministic ? "on" : "off");
        UserCommand(sz);
    }

    outputresume();
}


static void
DetailedAnalysisOK(GtkWidget * pw, AnalysisDetails * pDetails)
{
    EvalOK(pDetails->pwChequer, pDetails->pwChequer);
    EvalOK(pDetails->pwCube, pDetails->pwCube);
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static int
EvalDefaultSetting(evalcontext * pec, movefilter * pmf, const int fPlus)
{
    /* Look for predefined settings */
    for (int i = 0; i < NUM_SETTINGS; i++) {
        int fEval, fMoveFilter;

        if (SETTING_HIDDEN(i, fPlus))
            continue;           /* not offered here */

        fEval = !cmp_evalcontext(&aecSettings[i], pec);
        fMoveFilter = !aecSettings[i].nPlies || aiSettingsMoveFilter[i] < 0 ||
            (!pmf || equal_movefilters((movefilter(*)[MAX_FILTER_PLIES]) pmf,
                                       aaamfMoveFilterSettings[aiSettingsMoveFilter[i]]));

        if (fEval && fMoveFilter)
            return i;
    }

    return NUM_SETTINGS;
}

/* Descriptions of the adaptive levels, shown under the level selection of the analysis settings.
 * Measured on 4 matches of 25 points (73 games), see docs/adaptive_levels.txt. */
static const char *
LevelDescription(const int iSetting)
{
    switch (iSetting) {
    case SETTINGS_RAPID:
        return N_("Checker play: about 3.9 times faster than 3-ply; about 2.7 times stronger than 2-ply (by 3-ply analysis).\n"
                  "Cube decisions: 2-ply (same speed and accuracy as 2-ply).\n"
                  "Whole analysis (checker + cube): about 4.5 times faster than 3-ply.");
    case SETTINGS_CLASSIC:
        return N_("Checker play: about 2.1 times faster than 3-ply; about 5.5 times stronger than 2-ply (by 3-ply analysis).\n"
                  "Cube decisions: 2-ply (same speed and accuracy as 2-ply).\n"
                  "Whole analysis (checker + cube): about 2.5 times faster than 3-ply.");
    case SETTINGS_INSIGHT:
        return N_("Checker play: about 47% faster than 3-ply; about 35 times stronger than 2-ply (by 3-ply analysis), "
                  "practically matching 3-ply.\n"
                  "Cube decisions: 2-ply (same speed and accuracy as 2-ply).\n"
                  "Whole analysis (checker + cube): about 75% faster than 3-ply.");
    case SETTINGS_DEEP:
        return N_("Checker play: about 13.6 times faster than 4-ply; about 10% stronger than 3-ply (by 4-ply analysis).\n"
                  "Cube decisions: about 18 times faster than 4-ply; about 40 times stronger than 3-ply (by 4-ply analysis).\n"
                  "Whole analysis (checker + cube): about 15 times faster than 4-ply, about 9% slower than 3-ply.");
    case SETTINGS_ULTIMATE:
        return N_("Checker play: about 7.6 times faster than 4-ply; about 20% stronger than 3-ply (by 4-ply analysis).\n"
                  "Cube decisions: about 18 times faster than 4-ply; about 40 times stronger than 3-ply (by 4-ply analysis).\n"
                  "Whole analysis (checker + cube): about 9 times faster than 4-ply, about 82% slower than 3-ply.");
    case SETTINGS_APEX:
        return N_("Checker play: about 30% faster than 4-ply; about 2.7 times stronger than 3-ply (by 4-ply analysis).\n"
                  "Cube decisions: about 18 times faster than 4-ply; about 40 times stronger than 3-ply (by 4-ply analysis).\n"
                  "Whole analysis (checker + cube): about 65% faster than 4-ply, about 10 times slower than 3-ply.");
    default:
        return NULL;
    }
}

static void
UpdateLevelDescription(AnalysisDetails * pAnalDetails)
{
    const int nFirst = pAnalDetails->fWeakLevels ? 0 : SETTINGS_0PLY;
    const int iCombo = gtk_combo_box_get_active(GTK_COMBO_BOX(pAnalDetails->pwOptionMenu));
    const char *psz = NULL;

    if (!pAnalDetails->pwDescription)
        return;
    if (iCombo >= 0 && iCombo < ComboCount(pAnalDetails->fPlus, nFirst))
        psz = LevelDescription(ComboToSetting(iCombo, pAnalDetails->fPlus, nFirst));
    gtk_label_set_text(GTK_LABEL(pAnalDetails->pwDescription), psz ? _(psz) : "");
}

static void
UpdateSummaryEvalMenuSetting(AnalysisDetails * pAnalDetails)
{
    const int nFirst = pAnalDetails->fWeakLevels ? 0 : SETTINGS_0PLY;
    int chequerDefault = EvalDefaultSetting(pAnalDetails->esChequer, pAnalDetails->mfChequer, pAnalDetails->fPlus);
    int cubeDefault = EvalDefaultSetting(pAnalDetails->esCube, pAnalDetails->mfCube, pAnalDetails->fPlus);
    int setting = NUM_SETTINGS;
    int iCombo;

    if (chequerDefault == cubeDefault)
        setting = chequerDefault;

    iCombo = setting == NUM_SETTINGS ? -1 : SettingToCombo(setting, pAnalDetails->fPlus, nFirst);
    if (iCombo < 0)
        /* user defined (this also covers a weak level that was selected through user defined
         * while this combo box doesn't accept weak levels) */
        iCombo = ComboCount(pAnalDetails->fPlus, nFirst);

    gtk_combo_box_set_active(GTK_COMBO_BOX(pAnalDetails->pwOptionMenu), iCombo);
}

static void
ShowDetailedAnalysis(GtkWidget * button, AnalysisDetails * pDetails)
{
    GtkWidget *pwvbox, *pwFrame, *pwDialog, *hbox;
    pwDialog = GTKCreateDialog(pDetails->title,
                               DT_INFO, button, DIALOG_FLAG_MODAL | DIALOG_FLAG_CLOSEBUTTON,
                               G_CALLBACK(DetailedAnalysisOK), pDetails);

#if GTK_CHECK_VERSION(3,0,0)
    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hbox = gtk_hbox_new(FALSE, 0);
#endif

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), hbox);

    pwFrame = gtk_frame_new(_("Checker play"));
    box_append_compat(GTK_BOX(hbox), pwFrame, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);

    gtk_container_add(GTK_CONTAINER(pwFrame),
                      pDetails->pwChequer = EvalWidget(pDetails->esChequer, pDetails->mfChequer,
                                                       NULL, pDetails->mfChequer != NULL, pDetails->fPlus));

    pwFrame = gtk_frame_new(_("Cube decisions"));
    box_append_compat(GTK_BOX(hbox), pwFrame, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), pwvbox);

    box_append_compat(GTK_BOX(pwvbox),
                      pDetails->pwCube = EvalWidget(pDetails->esCube, (movefilter *) & pDetails->mfCube[9],
                                                    NULL, pDetails->mfCube != NULL, pDetails->fPlus), FALSE, FALSE, 0);

    if (pDetails->cubeDisabled)
        gtk_widget_set_sensitive(pDetails->pwCube, FALSE);

    GTKRunDialog(pwDialog);
    UpdateSummaryEvalMenuSetting(pDetails);
}

static void
SummaryMenuActivate(GtkComboBox * box, AnalysisDetails * pAnalDetails)
{
    const int nFirst = pAnalDetails->fWeakLevels ? 0 : SETTINGS_0PLY;
    const int iCombo = gtk_combo_box_get_active(box);
    int selected;

    UpdateLevelDescription(pAnalDetails);
    if (iCombo < 0 || iCombo >= ComboCount(pAnalDetails->fPlus, nFirst))
        return;                 /* user defined */
    selected = ComboToSetting(iCombo, pAnalDetails->fPlus, nFirst);

    /* set eval settings to predefined values */
    *pAnalDetails->esChequer = aecSettings[selected];
    *pAnalDetails->esCube = aecSettings[selected];

    if (pAnalDetails->mfChequer && aiSettingsMoveFilter[selected] >= 0)
        memcpy(pAnalDetails->mfChequer, aaamfMoveFilterSettings[aiSettingsMoveFilter[selected]],
               sizeof(aaamfMoveFilterSettings[aiSettingsMoveFilter[selected]]));
    if (pAnalDetails->mfCube && aiSettingsMoveFilter[selected] >= 0)
        memcpy(pAnalDetails->mfCube, aaamfMoveFilterSettings[aiSettingsMoveFilter[selected]],
               sizeof(aaamfMoveFilterSettings[aiSettingsMoveFilter[selected]]));
}

static GtkWidget *
AddLevelSettings(GtkWidget * pwFrame, AnalysisDetails * pAnalDetails)
{
    GtkWidget *vbox, *hbox, *pw2, *pwAdvanced, *vboxSpacer;
    int i;

#if GTK_CHECK_VERSION(3,0,0)
    vboxSpacer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vboxSpacer = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(vboxSpacer), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), vboxSpacer);

#if GTK_CHECK_VERSION(3,0,0)
    vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vbox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(vboxSpacer), vbox);

    /*
     * Frame with prefined settings
     */

#if GTK_CHECK_VERSION(3,0,0)
    pw2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
#else
    pw2 = gtk_vbox_new(FALSE, 4);
#endif
    box_append_compat(GTK_BOX(vbox), pw2, FALSE, FALSE, 0);

    /* option menu with selection of predefined settings */

    pAnalDetails->pwOptionMenu = gtk_combo_box_text_new();

    for (i = (pAnalDetails->fWeakLevels ? 0 : SETTINGS_0PLY); i < NUM_SETTINGS; i++)
        if (!SETTING_HIDDEN(i, pAnalDetails->fPlus))
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pAnalDetails->pwOptionMenu), Q_(aszSettings[i]));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pAnalDetails->pwOptionMenu), _("user defined"));
    g_signal_connect(G_OBJECT(pAnalDetails->pwOptionMenu), "changed", G_CALLBACK(SummaryMenuActivate), pAnalDetails);
    gtk_container_add(GTK_CONTAINER(pw2), pAnalDetails->pwOptionMenu);

    /* the analysis settings show a description of the selected level under the selection */
    if (pAnalDetails->fPlus) {
        GtkWidget *pwDescription = gtk_label_new("");

        gtk_label_set_line_wrap(GTK_LABEL(pwDescription), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(pwDescription), 70);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_set_halign(pwDescription, GTK_ALIGN_START);
#else
        gtk_misc_set_alignment(GTK_MISC(pwDescription), 0.0f, 0.5f);
#endif
        gtk_container_add(GTK_CONTAINER(pw2), pwDescription);
        pAnalDetails->pwDescription = pwDescription;
    }

    pwAdvanced = gtk_button_new_with_label(_("Advanced Settings..."));
    g_signal_connect(G_OBJECT(pwAdvanced), "clicked", G_CALLBACK(ShowDetailedAnalysis), (void *) pAnalDetails);
#if GTK_CHECK_VERSION(3,0,0)
    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hbox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(hbox), pwAdvanced, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(vbox), hbox, FALSE, FALSE, 4);
    UpdateSummaryEvalMenuSetting(pAnalDetails);
    return vboxSpacer;          /* Container */
}

#define CHECKUPDATE(button,flag,string) \
   n = gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( (button) ) ); \
   if ( n != (flag)){ \
           sprintf(sz, (string), n ? "on" : "off"); \
           UserCommand(sz); \
   }

#define ADJUSTSKILLUPDATE(button,flag,string) \
  if( gtk_adjustment_get_value ( paw->apadjSkill[(button)] ) != (gdouble)arSkillLevel[(flag)] ) \
  { \
     gchar buf[G_ASCII_DTOSTR_BUF_SIZE]; \
     sprintf(sz,  (string), g_ascii_formatd( buf, G_ASCII_DTOSTR_BUF_SIZE, \
                           "%0.3f", (gdouble) gtk_adjustment_get_value( paw->apadjSkill[(button)] ) ) ); \
     UserCommand(sz); \
  }

#define ADJUSTLUCKUPDATE(button,flag,string) \
  if( gtk_adjustment_get_value( paw->apadjLuck[(button)] ) != (gdouble)arLuckLevel[(flag)] ) \
  { \
     gchar buf[G_ASCII_DTOSTR_BUF_SIZE]; \
     sprintf(sz,  (string), g_ascii_formatd( buf, G_ASCII_DTOSTR_BUF_SIZE, \
                                   "%0.3f", (gdouble) gtk_adjustment_get_value( paw->apadjLuck[(button)] ) ) ); \
     UserCommand(sz); \
  }

/* choices for the number of moves shown in the analysis card (0 = all) */
static const int anAnalysisMovesChoices[] = { 3, 5, 10, 0 };

static void
AnalysisOK(GtkWidget * pw, analysiswidget * paw)
{

    char sz[128];
    int n, i;

    gtk_widget_hide(gtk_widget_get_toplevel(pw));

    /* no message boxes ("Analysis checker play will use the ... level", "Settings saved to ...") while the
     * choices of this dialog are applied: the player pressed OK, that is all he needs to know */
    outputoff();

    CHECKUPDATE(paw->pwMoves, fAnalyseMove, "set analysis moves %s")
    CHECKUPDATE(paw->pwCube, fAnalyseCube, "set analysis cube %s")
    CHECKUPDATE(paw->pwLuck, fAnalyseDice, "set analysis luck %s")
    CHECKUPDATE(paw->apwAnalysePlayers[0], afAnalysePlayers[0], "set analysis player 0 analyse %s")
    CHECKUPDATE(paw->apwAnalysePlayers[1], afAnalysePlayers[1], "set analysis player 1 analyse %s")
    CHECKUPDATE(paw->pwAutoDB, fAutoDB, "set automatic db %s")
    CHECKUPDATE(paw->pwBackgroundAnalysis, fBackgroundAnalysis, "set analysis background %s")

    n = gtk_combo_box_get_active(GTK_COMBO_BOX(paw->pwMovesShown));
    if (n >= 0 && n < (int) G_N_ELEMENTS(anAnalysisMovesChoices) && anAnalysisMovesChoices[n] != nAnalysisMovesShown) {
        if (anAnalysisMovesChoices[n])
            sprintf(sz, "set gui analysismoves %d", anAnalysisMovesChoices[n]);
        else
            strcpy(sz, "set gui analysismoves all");
        UserCommand(sz);
    }

    ADJUSTSKILLUPDATE(0, SKILL_DOUBTFUL, "set analysis threshold doubtful %s")
    ADJUSTSKILLUPDATE(1, SKILL_BAD, "set analysis threshold bad %s")
    ADJUSTSKILLUPDATE(2, SKILL_VERYBAD, "set analysis threshold verybad %s")

    ADJUSTLUCKUPDATE(0, LUCK_VERYGOOD, "set analysis threshold verylucky %s")
    ADJUSTLUCKUPDATE(1, LUCK_GOOD, "set analysis threshold lucky %s")
    ADJUSTLUCKUPDATE(2, LUCK_BAD, "set analysis threshold unlucky %s")
    ADJUSTLUCKUPDATE(3, LUCK_VERYBAD, "set analysis threshold veryunlucky %s")

    for (i = 0; i < NUM_AnalyzeFileSettings; ++i)
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwAnalyzeFileSetting[i])) && AnalyzeFileSettingDef != (analyzeFileSetting) i) {
                // g_message("new def: %d->%d\n", AnalyzeFileSettingDef,i);
            sprintf(sz, "set analysis filesetting %s", aszAnalyzeFileSettingCommands[i]);
            UserCommand(sz);
            break;
        }

    /* Score Map */

    for (i = 0; i < NUM_PLY; ++i)
        {if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapPly[i])) && scoreMapPlyDefault != (scoreMapPly) i) {
            sprintf(sz, "set scoremapply %s", aszScoreMapPlyCommands[i]);
            UserCommand(sz);
            break;
        } }


    for (i = 0; i < NUM_MATCH_LENGTH; ++i) {
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapMatchLength[i])) && scoreMapMatchLengthDefIdx != (scoreMapMatchLength) i) {
            sprintf(sz, "set scoremapmatchlength %s", aszScoreMapMatchLengthCommands[i]);
            UserCommand(sz);
            break;
        }
    }


    for (i = 0; i < NUM_LABEL; ++i)
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapLabel[i])) && scoreMapLabelDef != (scoreMapLabel) i) {
            sprintf(sz, "set scoremaplabel %s", aszScoreMapLabelCommands[i]);
            UserCommand(sz);
            break;
        }
    for (i = 0; i < NUM_JACOBY; ++i) {
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapJacoby[i])) && scoreMapJacobyDef != (scoreMapJacoby) i) {
            sprintf(sz, "set scoremapjacoby %s", aszScoreMapJacobyCommands[i]);
            UserCommand(sz);
            break;
        }
    }
    for (i = 0; i < NUM_CUBEDISP; ++i) {
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapCubeEquityDisplay[i])) && scoreMapCubeEquityDisplayDef != (scoreMapCubeEquityDisplay) i) {
            sprintf(sz, "set scoremapcubeequitydisplay %s", aszScoreMapCubeEquityDisplayCommands[i]);
            UserCommand(sz);
            break;
        }
    }
    for (i = 0; i < NUM_MOVEDISP; ++i) {
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapMoveEquityDisplay[i])) && scoreMapMoveEquityDisplayDef != (scoreMapMoveEquityDisplay) i) {
            sprintf(sz, "set scoremapmoveequitydisplay %s", aszScoreMapMoveEquityDisplayCommands[i]);
            UserCommand(sz);
            break;
        }
    }
    for (i = 0; i < NUM_COLOUR; ++i) {
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapColour[i])) && scoreMapColourDef != (scoreMapColour) i) {
            sprintf(sz, "set scoremapcolour %s", aszScoreMapColourCommands[i]);
            UserCommand(sz);
            break;
        }
    }
    for (i = 0; i < NUM_LAYOUT; ++i) {
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapLayout[i])) && scoreMapLayoutDef != (scoreMapLayout) i) {
            sprintf(sz, "set scoremaplayout %s", aszScoreMapLayoutCommands[i]);
            UserCommand(sz);
            break;
        }
    }

    SetEvalCommands("set analysis chequerplay eval", &paw->esChequer.ec, &esAnalysisChequer.ec);
    SetMovefilterCommands("set analysis movefilter", paw->aamf, aamfAnalysis);
    SetEvalCommands("set analysis cubedecision eval", &paw->esCube.ec, &esAnalysisCube.ec);

    n = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->pwHintSame));
    if (n != fEvalSameAsAnalysis) {
        sprintf(sz, "set eval sameasanalysis %s", n ? "yes" : "no");
        UserCommand(sz);
    }

    if (!fEvalSameAsAnalysis) {
        SetEvalCommands("set evaluation chequer eval", &paw->esEvalChequer.ec, &GetEvalChequer()->ec);
        SetMovefilterCommands("set evaluation movefilter", paw->aaEvalmf, *GetEvalMoveFilter());
        SetEvalCommands("set evaluation cubedecision eval", &paw->esEvalCube.ec, &GetEvalCube()->ec);
    }
    UserCommand("save settings");
    outputon();

    gtk_widget_destroy(gtk_widget_get_toplevel(pw));

}

#undef CHECKUPDATE
#undef ADJUSTSKILLUPDATE
#undef ADJUSTLUCKUPDATE

static void
AnalysisSet(analysiswidget * paw)
{

    int i;
    //char sz[128];


    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->pwMoves), fAnalyseMove);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->pwCube), fAnalyseCube);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->pwLuck), fAnalyseDice);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->pwAutoDB), fAutoDB);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->pwBackgroundAnalysis), fBackgroundAnalysis);

    {
        int iShown = 0;

        for (i = 0; i < (int) G_N_ELEMENTS(anAnalysisMovesChoices); ++i)
            if (anAnalysisMovesChoices[i] == nAnalysisMovesShown)
                iShown = i;
        gtk_combo_box_set_active(GTK_COMBO_BOX(paw->pwMovesShown), iShown);
    }

    for (i = 0; i < 2; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwAnalysePlayers[i]), afAnalysePlayers[i]);

    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjSkill[0]), arSkillLevel[SKILL_DOUBTFUL]);
    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjSkill[1]), arSkillLevel[SKILL_BAD]);
    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjSkill[2]), arSkillLevel[SKILL_VERYBAD]);
    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjLuck[0]), arLuckLevel[LUCK_VERYGOOD]);
    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjLuck[1]), arLuckLevel[LUCK_GOOD]);
    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjLuck[2]), arLuckLevel[LUCK_BAD]);
    gtk_adjustment_set_value(GTK_ADJUSTMENT(paw->apadjLuck[3]), arLuckLevel[LUCK_VERYBAD]);

    // g_message("initial def: %d\n", AnalyzeFileSettingDef);
    for (i = 0; i < NUM_AnalyzeFileSettings; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwAnalyzeFileSetting[i]), AnalyzeFileSettingDef == (analyzeFileSetting) i);

    /*Score Map*/

    for (i = 0; i < NUM_PLY; ++i){
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapPly[i]), scoreMapPlyDefault == (scoreMapPly)i);
    }

    for (i = 0; i < NUM_MATCH_LENGTH; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapMatchLength[i]), scoreMapMatchLengthDefIdx == (scoreMapMatchLength)i);

    for (i = 0; i < NUM_LABEL; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapLabel[i]), scoreMapLabelDef == (scoreMapLabel) i);

    for (i = 0; i < NUM_JACOBY; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapJacoby[i]), scoreMapJacobyDef == (scoreMapJacoby) i);

    for (i = 0; i < NUM_CUBEDISP; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapCubeEquityDisplay[i]), scoreMapCubeEquityDisplayDef == (scoreMapCubeEquityDisplay) i);

    for (i = 0; i < NUM_MOVEDISP; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapMoveEquityDisplay[i]), scoreMapMoveEquityDisplayDef == (scoreMapMoveEquityDisplay) i);

    for (i = 0; i < NUM_COLOUR; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapColour[i]), scoreMapColourDef == (scoreMapColour) i);

    for (i = 0; i < NUM_LAYOUT; ++i)
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->apwScoreMapLayout[i]), scoreMapLayoutDef == (scoreMapLayout) i);

}

static void
HintSameToggled(GtkWidget * UNUSED(notused), analysiswidget * paw)
{

    int active = !(gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->pwHintSame)));

    gtk_widget_set_sensitive(paw->pwCubeSummary, active);

}

static AnalysisDetails *
CreateEvalSettings(GtkWidget * pwParent, const char *title, evalcontext * pechequer, movefilter * pmfchequer,
                   evalcontext * pecube, movefilter * pmfcube, int fWeakLevels, int fPlus)
{
    AnalysisDetails *pAnalDetail = g_malloc(sizeof(AnalysisDetails));
    pAnalDetail->fPlus = fPlus;
    pAnalDetail->pwDescription = NULL;
    pAnalDetail->title = title;
    pAnalDetail->esChequer = pechequer;
    pAnalDetail->mfChequer = pmfchequer;
    pAnalDetail->esCube = pecube;
    pAnalDetail->mfCube = pmfcube;
    pAnalDetail->cubeDisabled = FALSE;
    pAnalDetail->fWeakLevels = fWeakLevels;

    pAnalDetail->pwSettingWidgets = AddLevelSettings(pwParent, pAnalDetail);
    return pAnalDetail;
}

//Module to add text
extern void
AddText(GtkWidget* pwBox, char* Text)
{
    GtkWidget * pwText = gtk_label_new(Text);
    GtkWidget * pwHBox;

#if GTK_CHECK_VERSION(3,0,0)
    pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwHBox = gtk_hbox_new(FALSE, 0);
#endif

    box_append_compat(GTK_BOX(pwBox), pwHBox, FALSE, FALSE, 4);
    box_append_compat(GTK_BOX(pwHBox), pwText, FALSE, FALSE, 0);
}


extern void
BuildRadioButtons(GtkWidget* pwvbox, GtkWidget* apwScoreMapFrame[], const char* frameTitle, const char* frameToolTip, const char* labelStrings[],
    int labelStringsLen, int toggleDefault) {
    /* Sub-function to build a new box with a new set of labels, with a whole bunch of needed parameters

    - pwvbox ----------
    | --title----------|
    | -- pwh2 -------- |
    | |text | options| |
    | ---------------- |
    --------------------
    */
    int* pi;
    int i;
    // GtkWidget* pwFrame;
    GtkWidget* pwh2;

    AddText(pwvbox, _(frameTitle));

//     pwFrame = gtk_frame_new(_(frameTitle));
//     box_append_compat(GTK_BOX(pwScoreMapBox), pwFrame, vAlignExpand, FALSE, 0);
//     gtk_widget_set_tooltip_text(pwFrame, _(frameToolTip));
//     gtk_widget_set_sensitive(pwFrame, sensitive);

#if GTK_CHECK_VERSION(3,0,0)
    pwh2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh2 = gtk_hbox_new(FALSE, 8);
#endif
//     gtk_container_add(GTK_CONTAINER(pwFrame), pwh2);

    box_append_compat(GTK_BOX(pwvbox), pwh2, FALSE, FALSE, 0);

    AddText(pwh2, ("   "));

    for (i = 0; i < labelStringsLen; i++) {
        if (i == 0)
            apwScoreMapFrame[0] = gtk_radio_button_new_with_label(NULL, _(labelStrings[0])); // First radio button
        else
            apwScoreMapFrame[i] = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(apwScoreMapFrame[0]), _(labelStrings[i])); // Associate this to the other radio buttons
        box_append_compat(GTK_BOX(pwh2), apwScoreMapFrame[i], FALSE, FALSE, 0);
        gtk_widget_set_tooltip_text(apwScoreMapFrame[i], _(frameToolTip));
        pi = (int*)g_malloc(sizeof(int));
        *pi = (int)i; // here use "=(int)labelEnum[i];" and put it in the input of the function if needed, while
             //  defining sth like " int labelEnum[] = { NUMBERS, ENGLISH, BOTH };" before calling the function
        g_object_set_data_full(G_OBJECT(apwScoreMapFrame[i]), "user_data", pi, g_free);
        if (toggleDefault == i) // again use "if (DefaultLabel==labelEnum[i])" if needed
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwScoreMapFrame[i]), 1); //we set this to toggle it on in case it's the default option
        //g_signal_connect(G_OBJECT(pw), "toggled", G_CALLBACK((*functionWhenToggled)), psm);
    }}



static void
append_scoremap_options(analysiswidget* paw)
{
    GtkWidget* pwvbox;
    GtkWidget* pwFrame;
    GtkWidget* pwv;

#if !GTK_CHECK_VERSION(3,0,0)
    GtkWidget* pwp;
#endif

    //BoardData* bd = BOARD(pwBoard)->board_data;

    int vAlignExpand = FALSE; // set to true to expand vertically the group of frames rather than packing them to the top
    //int evalPlies = 3;

    /* Display options */

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(paw->pwNoteBook), pwvbox, gtk_label_new(_("ScoreMap")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(paw->pwNoteBook), pwp, gtk_label_new(_("ScoreMap")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

    // #if GTK_CHECK_VERSION(3,0,0)
//     pwScoreMapBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
// #else
//     pwScoreMapBox = gtk_hbox_new(FALSE, 0);
// #endif
//     box_append_compat(GTK_BOX(pwvbox), pwScoreMapBox, FALSE, FALSE, 0);
    // AddText(pwvbox, _(frameTitle));

    pwFrame = gtk_frame_new(_("Default ScoreMap settings"));
    box_append_compat(GTK_BOX(pwvbox), pwFrame, vAlignExpand, FALSE, 0);
    gtk_widget_set_tooltip_text(pwFrame, _("Select the settings with which to initialize each new ScoreMap window"));
    gtk_widget_set_sensitive(pwFrame, TRUE);

#if GTK_CHECK_VERSION(3,0,0)
        pwv = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
#else
        pwv = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), pwv);

    BuildRadioButtons(pwv, paw->apwScoreMapPly,_("Evaluation strength:"), _("Select the ply at which to evaluate the equity at each score"), aszScoreMapPly, NUM_PLY, scoreMapPlyDefault);
    BuildRadioButtons(pwv, paw->apwScoreMapMatchLength,_("Simulated match length:"), _("Select the default match length for which to draw the ScoreMap; a variable length picks a length of 3 for current real short matches, 7 for long, and 5 otherwise."), aszScoreMapMatchLength, NUM_MATCH_LENGTH, scoreMapMatchLengthDefIdx);
    BuildRadioButtons(pwv, paw->apwScoreMapJacoby,_("Money-play analysis:"), _("Select the default Jacoby option in the money play analysis of the top-left ScoreMap square"), aszScoreMapJacoby, NUM_JACOBY, scoreMapJacobyDef);
    BuildRadioButtons(pwv, paw->apwScoreMapCubeEquityDisplay,_("Cube equity display:"), _("Select the default equity text to display in the squares of the cube ScoreMap"), aszScoreMapCubeEquityDisplay, NUM_CUBEDISP, scoreMapCubeEquityDisplayDef);
    BuildRadioButtons(pwv, paw->apwScoreMapMoveEquityDisplay,_("Move equity display:"), _("Select the default equity text to display in the squares of the move ScoreMap"), aszScoreMapMoveEquityDisplay, NUM_MOVEDISP, scoreMapMoveEquityDisplayDef);
    BuildRadioButtons(pwv, paw->apwScoreMapColour,_("In cube ScoreMaps, colour by:"), _("Select what equity to use when deciding to colour the cube ScoreMap"), aszScoreMapColour, NUM_COLOUR, scoreMapColourDef);
    BuildRadioButtons(pwv, paw->apwScoreMapLabel,_("Axis orientation:"), _("Select how to orient the ScoreMap axes by default"), aszScoreMapLabel, NUM_LABEL, scoreMapLabelDef);
    BuildRadioButtons(pwv, paw->apwScoreMapLayout,_("Option pane location:"), _("Decide where to place the options with respect to the ScoreMap table"), aszScoreMapLayout, NUM_LAYOUT, scoreMapLayoutDef);

}

static void
append_analysis_options(analysiswidget * paw)
{
    const char *aszSkillLabel[3] = { N_("Minor mistake:"), N_("Mistake:"), N_("Blunder:") };
    const char *aszLuckLabel[4] = { N_("Very lucky:"), N_("Lucky:"),
        N_("Unlucky:"), N_("Very unlucky:")
    };
    int i;
    // AnalysisDetails *pAnalDetailSettings1,*pAnalDetailSettings2;
    GtkWidget *pwPage, *pwFrame, *pwLabel, *pwSpin;
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwGrid;
#else
    GtkWidget *pwTable;
    GtkWidget* pwp;
#endif
    GtkWidget *hboxTop, *hboxMid, *hboxBottom, *vbox1, *vbox2, *vbox3, *hbox, *pwvbox;

    memcpy(&paw->esCube, &esAnalysisCube, sizeof(paw->esCube));
    memcpy(&paw->esChequer, &esAnalysisChequer, sizeof(paw->esChequer));
    memcpy(&paw->aamf, aamfAnalysis, sizeof(paw->aamf));

    memcpy(&paw->esEvalChequer, &esEvalChequer, sizeof(paw->esEvalChequer));
    memcpy(&paw->esEvalCube, &esEvalCube, sizeof(paw->esEvalCube));
    memcpy(&paw->aaEvalmf, aamfEval, sizeof(paw->aaEvalmf));

#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(pwvbox, GTK_ALIGN_START);
    gtk_widget_set_valign(pwvbox, GTK_ALIGN_START);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(paw->pwNoteBook), pwvbox, gtk_label_new(_("Analysis")));
#else
    pwvbox = gtk_vbox_new(FALSE, 0);
    pwp = gtk_alignment_new(0, 0, 0, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwp), 4);
    gtk_notebook_append_page(GTK_NOTEBOOK(paw->pwNoteBook), pwp, gtk_label_new(_("Analysis")));
    gtk_container_add(GTK_CONTAINER(pwp), pwvbox);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwPage = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
#else
    pwPage = gtk_hbox_new(FALSE, 6);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwPage), 8);
    box_append_compat(GTK_BOX(pwvbox), pwPage, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    vbox1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vbox1 = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwPage), vbox1, TRUE, TRUE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    hboxTop = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hboxTop = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(vbox1), hboxTop, TRUE, TRUE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    hboxMid = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    hboxBottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hboxMid = gtk_hbox_new(FALSE, 0);
    hboxBottom = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(vbox1), hboxMid, TRUE, TRUE, 0);
    box_append_compat(GTK_BOX(pwvbox), hboxBottom, TRUE, TRUE, 0);

    pwFrame = gtk_frame_new(_("Analysis"));
    box_append_compat(GTK_BOX(hboxTop), pwFrame, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);

#if GTK_CHECK_VERSION(3,0,0)
    vbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vbox2 = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), vbox2);

    paw->pwMoves = gtk_check_button_new_with_label(_("Checker play"));
    box_append_compat(GTK_BOX(vbox2), paw->pwMoves, FALSE, FALSE, 0);

    paw->pwCube = gtk_check_button_new_with_label(_("Cube decisions"));
    box_append_compat(GTK_BOX(vbox2), paw->pwCube, FALSE, FALSE, 0);

    paw->pwLuck = gtk_check_button_new_with_label(_("Luck"));
    box_append_compat(GTK_BOX(vbox2), paw->pwLuck, FALSE, FALSE, 0);

    for (i = 0; i < 2; ++i) {

        gchar *sz = g_strdup_printf(_("Analyse player %s"), ap[i].szName);

        paw->apwAnalysePlayers[i] = gtk_check_button_new_with_label(sz);
        box_append_compat(GTK_BOX(vbox2), paw->apwAnalysePlayers[i], FALSE, FALSE, 0);
        g_free(sz);

    }

    /* how many candidate moves the analysis card in the right panel shows (the best ones, plus the move played) */
    {
        GtkWidget *pwRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        GtkWidget *pwLbl = gtk_label_new(_("Moves shown in the analysis card:"));
        int k;

        gtk_widget_set_margin_top(pwRow, 6);
        gtk_box_pack_start(GTK_BOX(pwRow), pwLbl, FALSE, FALSE, 0);
        paw->pwMovesShown = gtk_combo_box_text_new();
        for (k = 0; k < (int) G_N_ELEMENTS(anAnalysisMovesChoices); ++k) {
            gchar *szN = anAnalysisMovesChoices[k] ? g_strdup_printf("%d", anAnalysisMovesChoices[k]) : g_strdup(_("All"));

            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(paw->pwMovesShown), szN);
            g_free(szN);
        }
        gtk_widget_set_tooltip_text(paw->pwMovesShown,
                                    _("How many of the best moves the analysis card shows. The move you played "
                                      "is always shown as well."));
        gtk_box_pack_start(GTK_BOX(pwRow), paw->pwMovesShown, FALSE, FALSE, 0);
        box_append_compat(GTK_BOX(vbox2), pwRow, FALSE, FALSE, 0);
    }
    pwFrame = gtk_frame_new(_("Skill thresholds"));
    box_append_compat(GTK_BOX(hboxMid), pwFrame, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);

#if GTK_CHECK_VERSION(3,0,0)
    pwGrid = gtk_grid_new();
    gtk_container_add(GTK_CONTAINER(pwFrame), pwGrid);
#else
    pwTable = gtk_table_new(5, 2, FALSE);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwTable);
#endif

    for (i = 0; i < 3; i++) {
        pwLabel = gtk_label_new(gettext(aszSkillLabel[i]));
        gtk_label_set_justify(GTK_LABEL(pwLabel), GTK_JUSTIFY_RIGHT);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_set_halign(pwLabel, GTK_ALIGN_START);
        gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
        gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 0, i, 1, 1);
#else
        gtk_misc_set_alignment(GTK_MISC(pwLabel), 0, 0.5);
        gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 0, 1, i, i + 1,
                         (GtkAttachOptions) (GTK_FILL), (GtkAttachOptions) (0), 0, 0);
#endif
    }

    for (i = 0; i < 3; i++) {
        paw->apadjSkill[i] = GTK_ADJUSTMENT(gtk_adjustment_new(1, 0, 1, 0.01, 0.05, 0));

        pwSpin = gtk_spin_button_new(GTK_ADJUSTMENT(paw->apadjSkill[i]), 1, 3);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pwSpin, 1, i, 1, 1);
        gtk_widget_set_hexpand(pwSpin, TRUE);
#else
        gtk_table_attach(GTK_TABLE(pwTable), pwSpin, 1, 2, i, i + 1,
                         (GtkAttachOptions) (GTK_EXPAND | GTK_FILL), (GtkAttachOptions) (0), 0, 0);
#endif
        gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pwSpin), TRUE);
    }

    pwFrame = gtk_frame_new(_("Luck thresholds"));
    box_append_compat(GTK_BOX(hboxMid), pwFrame, TRUE, TRUE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);

#if GTK_CHECK_VERSION(3,0,0)
    pwGrid = gtk_grid_new();
    gtk_container_add(GTK_CONTAINER(pwFrame), pwGrid);
#else
    pwTable = gtk_table_new(4, 2, FALSE);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwTable);
#endif

    for (i = 0; i < 4; i++) {
        pwLabel = gtk_label_new(gettext(aszLuckLabel[i]));
        gtk_label_set_justify(GTK_LABEL(pwLabel), GTK_JUSTIFY_RIGHT);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_set_halign(pwLabel, GTK_ALIGN_START);
        gtk_widget_set_valign(pwLabel, GTK_ALIGN_CENTER);
        gtk_grid_attach(GTK_GRID(pwGrid), pwLabel, 0, i, 1, 1);
#else
        gtk_misc_set_alignment(GTK_MISC(pwLabel), 0, 0.5);
        gtk_table_attach(GTK_TABLE(pwTable), pwLabel, 0, 1, i, i + 1,
                         (GtkAttachOptions) (GTK_FILL), (GtkAttachOptions) (0), 0, 0);
#endif
    }

    for (i = 0; i < 4; i++) {
        paw->apadjLuck[i] = GTK_ADJUSTMENT(gtk_adjustment_new(1, 0, 1, 0.01, 0.05, 0));

        pwSpin = gtk_spin_button_new(GTK_ADJUSTMENT(paw->apadjLuck[i]), 1, 2);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pwSpin, 1, i, 1, 1);
        gtk_widget_set_hexpand(pwSpin, TRUE);
#else
        gtk_table_attach(GTK_TABLE(pwTable), pwSpin, 1, 2, i, i + 1,
                         (GtkAttachOptions) (GTK_EXPAND | GTK_FILL), (GtkAttachOptions) (0), 0, 0);
#endif
        gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pwSpin), TRUE);
    }

    pwFrame = gtk_frame_new(_("Analysis Level"));
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);

#if GTK_CHECK_VERSION(3,0,0)
    vbox1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vbox1 = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(hboxTop), vbox1, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(vbox1), pwFrame, FALSE, FALSE, 0);

    /*giving a name to be able to g_free it later*/
    paw->pAnalDetailSettings1 = CreateEvalSettings(pwFrame, _("Analysis settings"),
            &paw->esChequer.ec, (movefilter *) &paw->aamf, &paw->esCube.ec, NULL, FALSE, TRUE);
//    pAnalDetailSettings1 = CreateEvalSettings(pwFrame, _("Analysis settings"),
//                                              &aw.esChequer.ec, (movefilter *) & aw.aamf, &aw.esCube.ec, NULL, FALSE);

#if GTK_CHECK_VERSION(3,0,0)
    box_append_compat(GTK_BOX(pwPage), gtk_separator_new(GTK_ORIENTATION_VERTICAL), TRUE, TRUE, 0);
#else
    box_append_compat(GTK_BOX(pwPage), gtk_vseparator_new(), TRUE, TRUE, 0);
#endif

    pwFrame = gtk_frame_new(_("Eval Hint/Tutor Level"));
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);
#if GTK_CHECK_VERSION(3,0,0)
    vbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vbox2 = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(vbox2), pwFrame, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwPage), vbox2, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    vbox1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    vbox1 = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), vbox1);

    paw->pwHintSame = gtk_check_button_new_with_label(_("Same as analysis"));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(paw->pwHintSame), fEvalSameAsAnalysis);
    g_signal_connect(G_OBJECT(paw->pwHintSame), "toggled", G_CALLBACK(HintSameToggled), paw);
#if GTK_CHECK_VERSION(3,0,0)
    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hbox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(hbox), paw->pwHintSame, FALSE, FALSE, 8);
    box_append_compat(GTK_BOX(vbox1), hbox, FALSE, FALSE, 0);

    paw->pAnalDetailSettings2 = CreateEvalSettings(vbox1, _("Hint/Tutor settings"),
                                              &paw->esEvalChequer.ec, (movefilter *) &paw->aaEvalmf, &paw->esEvalCube.ec,
                                              NULL, FALSE, FALSE);
    paw->pwCubeSummary = paw->pAnalDetailSettings2->pwSettingWidgets;

    //gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwPage);
    //AnalysisSet(paw);

    gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(paw->pwHintSame));

    HintSameToggled(NULL, paw);

#if GTK_CHECK_VERSION(3,0,0)
    vbox3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
#else
    vbox3 = gtk_vbox_new(FALSE, 0); //gtk_vbox_new (gboolean homogeneous, gint spacing);
#endif

    box_append_compat(GTK_BOX(hboxBottom), vbox3, TRUE, TRUE, 0);

    paw->pwAutoDB= gtk_check_button_new_with_label(_("Automatically add analysis to database"));
    box_append_compat(GTK_BOX(vbox3), paw->pwAutoDB, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(paw->pwAutoDB,
                                _("Whenever the analysis of a game or match is complete, automatically "
                                  "add it to the database. The database needs to have been defined in "
                                  "Settings -> Options -> Database"));


    paw->pwBackgroundAnalysis= gtk_check_button_new_with_label(_("Allow background analysis (experimental) "));
    box_append_compat(GTK_BOX(vbox3), paw->pwBackgroundAnalysis, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(paw->pwBackgroundAnalysis,
                                _("Allow browsing a match and its early analysis results while "
                                "analysis is still running in the background. Some features may be "
                                "disabled until the analysis is over."));

    BuildRadioButtons(vbox3, paw->apwAnalyzeFileSetting,
        _("Select the default file analysis settings (hover for details):"),
        _("- Batch analysis can analyze several files, but does not allow browsing the results at the same time\n "
        "- Single-file analysis can only analyze one file, but can work in the background. \n"
        "- Smart analysis will open the latest file in the most recently opened folder and/or the default import "
        "folder, then run the single-file analysis."),
        aszAnalyzeFileSetting, NUM_AnalyzeFileSettings, AnalyzeFileSettingDef);
    // BuildRadioButtons(vbox3, paw->apwAnalyzeFileSetting,  _("Select:"),   _("- Baanalysis."), aszAnalyzeFileSetting, NUM_AnalyzeFileSettings, AnalyzeFileSettingDef);

    // g_free(pAnalDetailSettings2); //<- not sure where to put it
    // g_free(pAnalDetailSettings1);

}

static GtkWidget *
AnalysisPages(analysiswidget * paw)
{

    paw->pwNoteBook = gtk_notebook_new();
    gtk_container_set_border_width(GTK_CONTAINER(paw->pwNoteBook), 8);

    append_analysis_options(paw);
    append_scoremap_options(paw);

    AnalysisSet(paw);

    return paw->pwNoteBook;
}

static void
AnalysisPageChange(GtkNotebook * UNUSED(notebook), gpointer * UNUSED(page), gint UNUSED(tabNumber), gpointer UNUSED(data))
{
    // if (tabNumber == relPage && !relPageActivated) {
    //     RelationalOptionsShown();
    //     relPageActivated = TRUE;
    // }
}

/* ---- the analysis level, for the new Settings dialog (gtkoptions.c) ----
 * Same predefined levels as the old analysis window (combo box: the levels in order, "user defined" last). */
#if GTK_CHECK_VERSION(3,0,0)
extern GtkWidget *
GTKAnalysisLevelCombo(void)
{
    GtkWidget *combo = gtk_combo_box_text_new();
    int i;

    for (i = SETTINGS_0PLY; i < NUM_SETTINGS; i++)
        if (!SETTING_HIDDEN(i, TRUE))
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), Q_(aszSettings[i]));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(combo), _("user defined"));
    return combo;
}

/* selects the level that matches the current analysis settings; returns the index of the combo row */
extern int
GTKAnalysisLevelLoad(GtkWidget * combo)
{
    int chequerDefault = EvalDefaultSetting(&esAnalysisChequer.ec, (movefilter *) aamfAnalysis, TRUE);
    int cubeDefault = EvalDefaultSetting(&esAnalysisCube.ec, NULL, TRUE);
    int iCombo = ComboCount(TRUE, SETTINGS_0PLY);       /* "user defined" */

    if (chequerDefault == cubeDefault && chequerDefault != NUM_SETTINGS) {
        int c = SettingToCombo(chequerDefault, TRUE, SETTINGS_0PLY);

        if (c >= 0)
            iCombo = c;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(combo), iCombo);
    return iCombo;
}

/* the long description of the level in a combo row (NULL for none) */
extern const char *
GTKAnalysisLevelText(int iCombo)
{
    const char *psz;

    if (iCombo < 0 || iCombo >= ComboCount(TRUE, SETTINGS_0PLY))
        return NULL;
    psz = LevelDescription(ComboToSetting(iCombo, TRUE, SETTINGS_0PLY));
    return psz ? _(psz) : NULL;
}

/* makes the analysis settings the chosen predefined level (nothing for "user defined"); the caller switches the
 * output off and saves the settings */
extern void
GTKAnalysisLevelApply(GtkWidget * combo)
{
    int iCombo = gtk_combo_box_get_active(GTK_COMBO_BOX(combo)), sel;

    if (iCombo < 0 || iCombo >= ComboCount(TRUE, SETTINGS_0PLY))
        return;
    sel = ComboToSetting(iCombo, TRUE, SETTINGS_0PLY);
    SetEvalCommands("set analysis chequerplay eval", &aecSettings[sel], &esAnalysisChequer.ec);
    if (aiSettingsMoveFilter[sel] >= 0)
        SetMovefilterCommands("set analysis movefilter", aaamfMoveFilterSettings[aiSettingsMoveFilter[sel]], aamfAnalysis);
    SetEvalCommands("set analysis cubedecision eval", &aecSettings[sel], &esAnalysisCube.ec);
}
#endif

extern void
SetAnalysis(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
     GtkWidget *pwDialog, *pwAnalysisSettings;
     analysiswidget aw;
    // AnalysisDetails *pAnalDetailSettings1 = NULL;
    // AnalysisDetails *pAnalDetailSettings2 = NULL;

    pwDialog = GTKCreateDialog(_("SHARK - Analysis Settings"),
                               DT_QUESTION, NULL, DIALOG_FLAG_MODAL, G_CALLBACK(AnalysisOK), &aw);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwAnalysisSettings = AnalysisPages(&aw));

    g_signal_connect(G_OBJECT(pwAnalysisSettings), "switch-page", G_CALLBACK(AnalysisPageChange), NULL);

    AnalysisSet(&aw);

    GTKRunDialog(pwDialog);
    g_free(aw.pAnalDetailSettings1);
    g_free(aw.pAnalDetailSettings2);
}

/* ---- the detail windows of the analysis level and of the hint/tutor level, for the new Settings dialog ----
 * Only the table of checker play and cube decisions (lookahead, pruning, cubeful, noise, move filter) opens; the
 * choices are applied and saved when the window is closed. */
static void
EvalAdvanced(GtkWidget * parent, const char *title, evalsetup * pesChequer, evalsetup * pesCube,
             movefilter aamf[MAX_FILTER_PLIES][MAX_FILTER_PLIES], int fPlus,
             const char *szChequerCmd, const char *szCubeCmd, const char *szFilterCmd)
{
    evalsetup esChequer = *pesChequer, esCube = *pesCube;
    movefilter aamfNew[MAX_FILTER_PLIES][MAX_FILTER_PLIES];
    AnalysisDetails d;

    memcpy(aamfNew, aamf, sizeof(aamfNew));
    memset(&d, 0, sizeof d);
    d.title = title;
    d.esChequer = &esChequer.ec;
    d.mfChequer = (movefilter *) aamfNew;
    d.esCube = &esCube.ec;
    d.mfCube = NULL;
    d.fPlus = fPlus;
    d.pwOptionMenu = g_object_ref_sink(gtk_combo_box_text_new());       /* ShowDetailedAnalysis refreshes it */
    ShowDetailedAnalysis(parent, &d);
    g_object_unref(d.pwOptionMenu);

    outputoff();
    SetEvalCommands(szChequerCmd, &esChequer.ec, &pesChequer->ec);
    SetMovefilterCommands(szFilterCmd, aamfNew, aamf);
    SetEvalCommands(szCubeCmd, &esCube.ec, &pesCube->ec);
    UserCommand("save settings");
    outputon();
}

extern void
GTKAnalysisAdvanced(GtkWidget * parent)
{
    EvalAdvanced(parent, _("Analysis settings"), &esAnalysisChequer, &esAnalysisCube, aamfAnalysis, TRUE,
                 "set analysis chequerplay eval", "set analysis cubedecision eval", "set analysis movefilter");
}

extern void
GTKHintAdvanced(GtkWidget * parent)
{
    EvalAdvanced(parent, _("Hint/Tutor settings"), &esEvalChequer, &esEvalCube, aamfEval, FALSE,
                 "set evaluation chequer eval", "set evaluation cubedecision eval", "set evaluation movefilter");
}

/* radio buttons of a player in the Players window */
#define PR_HUMAN    0
#define PR_GNU      1
#define PR_BOT      2           /* "Bot Players": a GNU player with a personality (bots folder) */
#define PR_EXTERNAL 3

typedef struct {
    int *pfOK;
    player *ap;
    GtkWidget *apwName[2], *apwRadio[2][4], *apwSocket[2], *apwExternal[2];
    GtkWidget *apwBotBox[2], *apwBotCombo[2], *apwBotDesc[2];
    GList *plBots;              /* botlistentry of the bots folder (same for both players) */
    char aszSocket[2][128];
    char aszBot[2][128];        /* personality file chosen for a "Bot Players" player */
    int afBot[2];               /* TRUE: "Bot Players" is chosen */
    evalsetup esChequer[2];
    evalsetup esCube[2];
    AnalysisDetails *pLevelSettings[2];
    int fBuilding;              /* TRUE while the window is being built (no automatic name changes) */
} playerswidget;

/* the bot that is selected in the list of player i (NULL if none) */
static const botlistentry *
PlayersSelectedBot(playerswidget * ppw, int i)
{
    const gint n = gtk_combo_box_get_active(GTK_COMBO_BOX(ppw->apwBotCombo[i]));

    return (n < 0) ? NULL : (const botlistentry *) g_list_nth_data(ppw->plBots, (guint) n);
}

static void
PlayersShowBotDescription(playerswidget * ppw, int i)
{
    const botlistentry *pbe = PlayersSelectedBot(ppw, i);
    char *sz;

    if (!pbe)
        sz = g_strdup("");
    else if (pbe->szError)
        sz = g_strdup_printf(_("Error: %s"), pbe->szError);
    else
        sz = g_strdup(pbe->szDescription);

    gtk_label_set_text(GTK_LABEL(ppw->apwBotDesc[i]), sz);
    g_free(sz);
}

/* the name of the bot becomes the name of the player */
static void
PlayersFillBotName(playerswidget * ppw, int i)
{
    const botlistentry *pbe = PlayersSelectedBot(ppw, i);

    if (pbe && !pbe->szError)
        gtk_entry_set_text(GTK_ENTRY(ppw->apwName[i]), pbe->szName);
}

static void
PlayerBotChanged(GtkWidget * pw, playerswidget * ppw)
{
    const int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pw), "player"));

    PlayersShowBotDescription(ppw, i);
    if (!ppw->fBuilding && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ppw->apwRadio[i][PR_BOT])))
        PlayersFillBotName(ppw, i);
}

static void
PlayerBotRadioToggled(GtkWidget * pw, playerswidget * ppw)
{
    const int i = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pw), "player"));

    if (!ppw->fBuilding && gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pw)))
        PlayersFillBotName(ppw, i);
}

static void
PlayerTypeToggled(GtkWidget * UNUSED(pw), playerswidget * ppw)
{
    int i;

    for (i = 0; i < 2; i++) {
        gtk_widget_set_sensitive(ppw->pLevelSettings[i]->pwSettingWidgets,
                                 gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ppw->apwRadio[i][PR_GNU])));
        gtk_widget_set_sensitive(ppw->apwBotBox[i],
                                 gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ppw->apwRadio[i][PR_BOT])));
        gtk_widget_set_sensitive(ppw->apwExternal[i],
                                 gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(ppw->apwRadio[i][PR_EXTERNAL])));
    }
}

static GtkWidget *
PlayersPage(playerswidget * ppw, int i, const char *title)
{
    GtkWidget *pw, *pwFrame, *pwVBox;

    pwFrame = gtk_frame_new(title);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 4);
#if GTK_CHECK_VERSION(3,0,0)
    pwVBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVBox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwFrame), pwVBox);

#if GTK_CHECK_VERSION(3,0,0)
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pw = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pw), 4);
    gtk_container_add(GTK_CONTAINER(pwVBox), pw);
    gtk_container_add(GTK_CONTAINER(pw), gtk_label_new(_("Default Name:")));
    gtk_container_add(GTK_CONTAINER(pw), ppw->apwName[i] = gtk_entry_new());
    gtk_entry_set_text(GTK_ENTRY(ppw->apwName[i]), (ppw->ap[i].szName));

    gtk_container_add(GTK_CONTAINER(pwVBox), ppw->apwRadio[i][0] = gtk_radio_button_new_with_label(NULL, _("Human")));

    gtk_container_add(GTK_CONTAINER(pwVBox),
                      ppw->apwRadio[i][1] =
                      gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(ppw->apwRadio[i][0]),
                                                                  _("SHARK")));

    memcpy(&ppw->esCube[i], &ppw->ap[i].esChequer.ec, sizeof(ppw->esCube[i]));
    memcpy(&ppw->esChequer[i], &ppw->ap[i].esCube.ec, sizeof(ppw->esChequer[i]));

    ppw->pLevelSettings[i] = CreateEvalSettings(pwVBox, _("SHARK settings"),
                                                &ppw->ap[i].esChequer.ec, (movefilter *) ppw->ap[i].aamf,
                                                &ppw->ap[i].esCube.ec, NULL, FALSE, FALSE);

    /* Bot Players: a GNU player with a personality from the bots folder */
    gtk_container_add(GTK_CONTAINER(pwVBox),
                      ppw->apwRadio[i][PR_BOT] =
                      gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(ppw->apwRadio[i][PR_HUMAN]),
                                                                  _("Bot Players")));
    g_object_set_data(G_OBJECT(ppw->apwRadio[i][PR_BOT]), "player", GINT_TO_POINTER(i));

#if GTK_CHECK_VERSION(3,0,0)
    ppw->apwBotBox[i] = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
#else
    ppw->apwBotBox[i] = gtk_vbox_new(FALSE, 2);
    pw = gtk_hbox_new(FALSE, 4);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(ppw->apwBotBox[i]), 4);
    gtk_container_add(GTK_CONTAINER(pwVBox), ppw->apwBotBox[i]);
    gtk_container_add(GTK_CONTAINER(ppw->apwBotBox[i]), pw);
    gtk_container_add(GTK_CONTAINER(pw), gtk_label_new(_("Bot:")));
    ppw->apwBotCombo[i] = gtk_combo_box_text_new();
    g_object_set_data(G_OBJECT(ppw->apwBotCombo[i]), "player", GINT_TO_POINTER(i));
    gtk_container_add(GTK_CONTAINER(pw), ppw->apwBotCombo[i]);

    ppw->apwBotDesc[i] = gtk_label_new("");
    gtk_label_set_line_wrap(GTK_LABEL(ppw->apwBotDesc[i]), TRUE);
    gtk_label_set_width_chars(GTK_LABEL(ppw->apwBotDesc[i]), 40);
    gtk_label_set_max_width_chars(GTK_LABEL(ppw->apwBotDesc[i]), 50);
    gtk_misc_set_alignment(GTK_MISC(ppw->apwBotDesc[i]), 0.0f, 0.0f);
    gtk_container_add(GTK_CONTAINER(ppw->apwBotBox[i]), ppw->apwBotDesc[i]);

    {
        GList *pl;
        gint iActive = -1, n = 0;

        for (pl = ppw->plBots; pl; pl = g_list_next(pl), ++n) {
            const botlistentry *pbe = (const botlistentry *) pl->data;
            char *szLabel;

            if (pbe->szError)
                szLabel = g_strdup_printf(_("%s (error)"), pbe->szFile);
            else
                szLabel = g_strdup(pbe->szName);
            gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(ppw->apwBotCombo[i]), szLabel);
            g_free(szLabel);

            if (ppw->ap[i].pPersona && !strcmp(pbe->szFile, BotPersonaFileName(ppw->ap[i].pPersona)))
                iActive = n;
        }
        if (iActive < 0 && ppw->plBots)
            iActive = 0;
        gtk_combo_box_set_active(GTK_COMBO_BOX(ppw->apwBotCombo[i]), iActive);

        if (!ppw->plBots) {
            char *szFolder = BotPersonaFolder();
            char *szMsg = g_strdup_printf(_("No bots found in %s"), szFolder);

            gtk_label_set_text(GTK_LABEL(ppw->apwBotDesc[i]), szMsg);
            gtk_widget_set_sensitive(ppw->apwRadio[i][PR_BOT], FALSE);
            g_free(szMsg);
            g_free(szFolder);
        } else
            PlayersShowBotDescription(ppw, i);

        /* the player uses this bot at the moment: "Bot Players" is the right radio button */
        ppw->afBot[i] = (ppw->ap[i].pt == PLAYER_GNU && ppw->ap[i].pPersona && iActive >= 0 &&
                         !strcmp(((const botlistentry *) g_list_nth_data(ppw->plBots, (guint) iActive))->szFile,
                                 BotPersonaFileName(ppw->ap[i].pPersona)));
    }

    gtk_container_add(GTK_CONTAINER(pwVBox),
                      ppw->apwRadio[i][PR_EXTERNAL] =
                      gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(ppw->apwRadio[i][PR_HUMAN]),
                                                                  _("External")));
#if GTK_CHECK_VERSION(3,0,0)
    ppw->apwExternal[i] = pw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    ppw->apwExternal[i] = pw = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pw), 4);
    gtk_widget_set_sensitive(pw, ap[i].pt == PLAYER_EXTERNAL);
    gtk_container_add(GTK_CONTAINER(pwVBox), pw);
    gtk_container_add(GTK_CONTAINER(pw), gtk_label_new(_("Socket:")));
    gtk_container_add(GTK_CONTAINER(pw), ppw->apwSocket[i] = gtk_entry_new());
    if (ap[i].szSocket)
        gtk_entry_set_text(GTK_ENTRY(ppw->apwSocket[i]), ap[i].szSocket);

    {
        int iRadio = PR_HUMAN;

        if (ap[i].pt == PLAYER_GNU)
            iRadio = ppw->afBot[i] ? PR_BOT : PR_GNU;
        else if (ap[i].pt == PLAYER_EXTERNAL)
            iRadio = PR_EXTERNAL;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(ppw->apwRadio[i][iRadio]), TRUE);
    }

    g_signal_connect(G_OBJECT(ppw->apwRadio[i][PR_GNU]), "toggled", G_CALLBACK(PlayerTypeToggled), ppw);
    g_signal_connect(G_OBJECT(ppw->apwRadio[i][PR_BOT]), "toggled", G_CALLBACK(PlayerTypeToggled), ppw);
    g_signal_connect(G_OBJECT(ppw->apwRadio[i][PR_BOT]), "toggled", G_CALLBACK(PlayerBotRadioToggled), ppw);
    g_signal_connect(G_OBJECT(ppw->apwRadio[i][PR_EXTERNAL]), "toggled", G_CALLBACK(PlayerTypeToggled), ppw);
    g_signal_connect(G_OBJECT(ppw->apwBotCombo[i]), "changed", G_CALLBACK(PlayerBotChanged), ppw);

    return pwFrame;
}

static void
PlayersOK(GtkWidget * pw, playerswidget * pplw)
{

    int i;

    /* First check the chosen bots: a bot file with an error cannot be used, and
     * then nothing is applied (the window stays open). */
    for (i = 0; i < 2; i++)
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pplw->apwRadio[i][PR_BOT]))) {
            const botlistentry *pbe = PlayersSelectedBot(pplw, i);

            if (!pbe) {
                GTKMessage(_("No bot is selected."), DT_ERROR);
                return;
            }
            if (pbe->szError) {
                char *szMsg = g_strdup_printf(_("The bot `%s' cannot be used:\n\n%s\n\nNo changes were made."),
                                              pbe->szFile, pbe->szError);

                GTKMessage(szMsg, DT_ERROR);
                g_free(szMsg);
                return;
            }
        }

    *pplw->pfOK = TRUE;

    for (i = 0; i < 2; i++) {
        g_strlcpy(pplw->ap[i].szName, gtk_entry_get_text(GTK_ENTRY(pplw->apwName[i])), MAX_NAME_LEN);

        pplw->afBot[i] = FALSE;
        if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pplw->apwRadio[i][PR_HUMAN]))) {
            pplw->ap[i].pt = PLAYER_HUMAN;
        } else if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pplw->apwRadio[i][PR_EXTERNAL]))) {
            pplw->ap[i].pt = PLAYER_EXTERNAL;
        } else {
            /* "GNU Backgammon" or "Bot Players": both are GNU players */
            pplw->ap[i].pt = PLAYER_GNU;
            if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pplw->apwRadio[i][PR_BOT]))) {
                pplw->afBot[i] = TRUE;
                g_strlcpy(pplw->aszBot[i], PlayersSelectedBot(pplw, i)->szFile, 128);
            }
        }

        g_strlcpy(pplw->aszSocket[i], gtk_entry_get_text(GTK_ENTRY(pplw->apwSocket[i])), 128);
    }

    /* Two players cannot have the same name: when two bots are the same, the
     * second one gets " 2" behind its name. */
    if ((pplw->afBot[0] || pplw->afBot[1]) && !CompareNames(pplw->ap[0].szName, pplw->ap[1].szName)) {
        char *szName = pplw->ap[1].szName;

        if (strlen(szName) + 2 >= MAX_NAME_LEN)
            szName[MAX_NAME_LEN - 3] = '\0';        /* make room for the suffix */
        strcat(szName, " 2");
    }

    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
SetPlayers(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    GtkWidget *pwDialog, *pwHBox;
    int fOK = FALSE;
    player apTemp[2];
    playerswidget plw;

    memcpy(apTemp, ap, sizeof ap);

    g_strlcpy(apTemp[0].szName, default_names[0], MAX_NAME_LEN);
    g_strlcpy(apTemp[1].szName, default_names[1], MAX_NAME_LEN);

    plw.ap = apTemp;
    plw.pfOK = &fOK;
    plw.plBots = BotPersonaList();      /* the bots folder is read every time this window opens */
    plw.fBuilding = TRUE;

    pwDialog =
        GTKCreateDialog(_("SHARK - Players"), DT_QUESTION,
                        NULL, DIALOG_FLAG_MODAL, G_CALLBACK(PlayersOK), &plw);

#if GTK_CHECK_VERSION(3,0,0)
    pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwHBox = gtk_hbox_new(FALSE, 0);
#endif

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwHBox);
    box_append_compat(GTK_BOX(pwHBox), PlayersPage(&plw, 0, _("Player 0")), FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwHBox), PlayersPage(&plw, 1, _("Player 1")), FALSE, FALSE, 0);
    PlayerTypeToggled(NULL, &plw);
    plw.fBuilding = FALSE;

    GTKRunDialog(pwDialog);

    free(plw.pLevelSettings[0]);
    free(plw.pLevelSettings[1]);
    BotPersonaListFree(plw.plBots);

    if (fOK) {
        char sz[256];

        outputpostpone();

        sprintf(sz, "set defaultnames \"%s\" \"%s\"", apTemp[0].szName, apTemp[1].szName);
        UserCommand(sz);

        for (int i = 0; i < 2; i++) {
            /* NB: this comparison is case-sensitive, and does not use
             * CompareNames(), so that the user can modify the case of
             * names. */
            switch (apTemp[i].pt) {
            case PLAYER_HUMAN:
                if (ap[i].pt != PLAYER_HUMAN) {
                    sprintf(sz, "set player %d human", i);
                    UserCommand(sz);
                }
                break;

            case PLAYER_GNU:
                if (ap[i].pt != PLAYER_GNU) {
                    sprintf(sz, "set player %d gnubg", i);
                    UserCommand(sz);
                }

                if (plw.afBot[i]) {
                    /* Bot Players: the ply, move filter and cube settings come from the
                     * bot file. The personality is attached last, so that its cube ply
                     * is not overwritten. */
                    sprintf(sz, "set player %d personality %s", i, plw.aszBot[i]);
                    UserCommand(sz);
                    break;
                }

                /* plain GNU Backgammon: no personality */
                if (ap[i].pPersona) {
                    sprintf(sz, "set player %d personality none", i);
                    UserCommand(sz);
                }

                /* FIXME another temporary hack (should be some way to set
                 * chequer and cube parameters independently) */
                sprintf(sz, "set player %d chequer evaluation", i);
                SetEvalCommands(sz, &apTemp[i].esChequer.ec, &ap[i].esChequer.ec);
                sprintf(sz, "set player %d movefilter", i);
                SetMovefilterCommands(sz, apTemp[i].aamf, ap[i].aamf);
                sprintf(sz, "set player %d cube evaluation", i);
                SetEvalCommands(sz, &apTemp[i].esCube.ec, &ap[i].esCube.ec);
                break;

            case PLAYER_EXTERNAL:
                if (ap[i].pt != PLAYER_EXTERNAL || strcmp(ap[i].szSocket, plw.aszSocket[i])) {
                    sprintf(sz, "set player %d external %s", i, plw.aszSocket[i]);
                    UserCommand(sz);
                }
                break;
            }
        }

        UserCommand("save settings");
        outputresume();
    }
}

static void
SetOptions(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{

    GTKSetOptions();

}

/* "Settings" everywhere (left menu, top bar, start screen, classic menu) opens the new Settings dialog; the old
 * Options window is still reachable from its Advanced page */
static void
SetNewSettings(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    GTKSettingsDialog();
}

/* Language screen name, code and flag name */
static char *aaszLang[][3] = {
    {N_("System default"), "system", NULL},
    {N_("Czech"), "cs_CZ.UTF-8", "flags/czech.png"},
    {N_("Danish"), "da_DK.UTF-8", "flags/denmark.png"},
    {N_("English (GB)"), "en_GB.UTF-8", "flags/uk.png"},
    {N_("English (US)"), "en_US.UTF-8", "flags/usa.png"},
    {N_("Finnish"), "fi_FI.UTF-8", "flags/finland.png"},
    {N_("French"), "fr_FR.UTF-8", "flags/france.png"},
    {N_("German"), "de_DE.UTF-8", "flags/germany.png"},
    {N_("Greek"), "el_GR.UTF-8", "flags/greece.png"},
    {N_("Icelandic"), "is_IS.UTF-8", "flags/iceland.png"},
    {N_("Italian"), "it_IT.UTF-8", "flags/italy.png"},
    {N_("Japanese"), "ja_JP.UTF-8", "flags/japan.png"},
    {N_("Portuguese (Brazil)"), "pt_BR.UTF-8", "flags/brazil.png"},
    {N_("Romanian"), "ro_RO.UTF-8", "flags/romania.png"},
    {N_("Russian"), "ru_RU.UTF-8", "flags/russia.png"},
    {N_("Spanish"), "es_ES.UTF-8", "flags/spain.png"},
    {N_("Turkish"), "tr_TR.UTF-8", "flags/turkey.png"},
    {NULL, NULL, NULL}
};

static void
TranslateWidgets(GtkWidget * p)
{
    if (GTK_IS_CONTAINER(p)) {
        GList *pl = gtk_container_get_children(GTK_CONTAINER(p));
        while (pl) {
            TranslateWidgets(pl->data);
            pl = pl->next;
        }
        g_list_free(pl);
    }
    if (GTK_IS_LABEL(p)) {
        char *name = (char *) g_object_get_data(G_OBJECT(p), "lang");
        gtk_label_set_text(GTK_LABEL(p), _(name));
    }
}

static void
SetLangDialogText(void)
{
    gtk_window_set_title(GTK_WINDOW(pwLangDialog), _("Select language"));
    TranslateWidgets(pwLangDialog);
}

static void
SetLangOk(void)
{
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pwLangRadio1)))
        newLang = aaszLang[0][1];
    else
        newLang = (char *) g_object_get_data(G_OBJECT(curSel), "lang");

    gtk_widget_destroy(pwLangDialog);
}

static gboolean
FlagClicked(GtkWidget * pw, GdkEventButton * event, void *UNUSED(dummy))
{
    /* Manually highlight clicked flag */
    GtkWidget *frame, *eb;
#if GTK_CHECK_VERSION(3,0,0)
    GdkRGBA color;
#endif

    if (event && event->type == GDK_2BUTTON_PRESS && curSel == pw)
        SetLangOk();

    if (curSel == pw)
        return FALSE;

    if (curSel) {               /* Reset old item */
        frame = gtk_bin_get_child(GTK_BIN(curSel));
        eb = gtk_bin_get_child(GTK_BIN(frame));
        gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_NONE);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_override_background_color(eb, GTK_STATE_FLAG_NORMAL, NULL);
#else
        gtk_widget_modify_bg(eb, GTK_STATE_NORMAL, NULL);
#endif
    }

    curSel = pw;
    frame = gtk_bin_get_child(GTK_BIN(pw));
    eb = gtk_bin_get_child(GTK_BIN(frame));

    gtk_frame_set_shadow_type(GTK_FRAME(gtk_bin_get_child(GTK_BIN(pw))), GTK_SHADOW_ETCHED_OUT);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_style_context_get_background_color(gtk_widget_get_style_context(eb), GTK_STATE_FLAG_SELECTED, &color);
    gtk_widget_override_background_color(eb, GTK_STATE_FLAG_NORMAL, &color);
#else
    gtk_widget_modify_bg(eb, GTK_STATE_NORMAL, &gtk_widget_get_style(pwMain)->bg[GTK_STATE_SELECTED]);
#endif

    if (SetupLanguage((char *) g_object_get_data(G_OBJECT(curSel), "lang")))
        /* Immediately translate this dialog */
        SetLangDialogText();
    else
        outputerrf(_("Locale '%s' not supported by C library."), (char *) g_object_get_data(G_OBJECT(curSel), "lang"));

    gtk_widget_set_sensitive(DialogArea(pwLangDialog, DA_OK), TRUE);

    return FALSE;
}

static GtkWidget *
GetFlagWidget(char *language, char *langCode, const char *flagfilename)
{                               /* Create a flag */
    GtkWidget *eb, *eb2, *vbox, *lab1;
    GtkWidget *frame;
#if GTK_CHECK_VERSION(3,0,0)
    GdkRGBA color;
#endif
    GError *pix_error = NULL;

    eb = gtk_event_box_new();
#if GTK_CHECK_VERSION(3,0,0)
    gtk_style_context_get_background_color(gtk_widget_get_style_context(eb), GTK_STATE_FLAG_NORMAL, &color);
    gtk_widget_override_background_color(eb, GTK_STATE_FLAG_INSENSITIVE, &color);
#else
    gtk_widget_modify_bg(eb, GTK_STATE_INSENSITIVE, &gtk_widget_get_style(pwMain)->bg[GTK_STATE_NORMAL]);
#endif
    frame = gtk_frame_new(NULL);
    gtk_frame_set_shadow_type(GTK_FRAME(frame), GTK_SHADOW_NONE);
    gtk_container_add(GTK_CONTAINER(eb), frame);

    eb2 = gtk_event_box_new();
#if GTK_CHECK_VERSION(3,0,0)
    gtk_style_context_get_background_color(gtk_widget_get_style_context(eb2), GTK_STATE_FLAG_NORMAL, &color);
    gtk_widget_override_background_color(eb2, GTK_STATE_FLAG_INSENSITIVE, &color);
#else
    gtk_widget_modify_bg(eb2, GTK_STATE_INSENSITIVE, &gtk_widget_get_style(pwMain)->bg[GTK_STATE_NORMAL]);
#endif
    gtk_container_add(GTK_CONTAINER(frame), eb2);

#if GTK_CHECK_VERSION(3,0,0)
    vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
#else
    vbox = gtk_vbox_new(FALSE, 5);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(vbox), 5);
    gtk_container_add(GTK_CONTAINER(eb2), vbox);

    if (flagfilename) {
        char *file = BuildFilename(flagfilename);
        GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file(file, &pix_error);

        if (pix_error)
            outputerrf(_("Failed to open flag image: %s\n"), file);
        else {
            GtkWidget *image = gtk_image_new_from_pixbuf(pixbuf);
            box_append_compat(GTK_BOX(vbox), image, FALSE, FALSE, 0);
        }
        g_free(file);
    }
    lab1 = gtk_label_new(NULL);
    gtk_widget_set_size_request(lab1, 80, -1);
    box_append_compat(GTK_BOX(vbox), lab1, FALSE, FALSE, 0);
    g_object_set_data(G_OBJECT(lab1), "lang", language);

    g_signal_connect(G_OBJECT(eb), "button_press_event", G_CALLBACK(FlagClicked), NULL);

    g_object_set_data(G_OBJECT(eb), "lang", langCode);

    return eb;
}

static int
defclick(GtkWidget * UNUSED(pw), void *UNUSED(dummy), GtkWidget * table)
{
    gtk_widget_set_sensitive(table, FALSE);
    SetupLanguage("");
    SetLangDialogText();
    gtk_widget_set_sensitive(DialogArea(pwLangDialog, DA_OK), TRUE);
    return FALSE;
}

static int
selclick(GtkWidget * UNUSED(pw), void *UNUSED(dummy), GtkWidget * table)
{
    gtk_widget_set_sensitive(table, TRUE);
    if (curSel) {
        SetupLanguage((char *) g_object_get_data(G_OBJECT(curSel), "lang"));
        SetLangDialogText();
    } else
        gtk_widget_set_sensitive(DialogArea(pwLangDialog, DA_OK), FALSE);

    return FALSE;
}

static void
SetWidgetLabelLang(GtkWidget * pw, char *text)
{
    if (GTK_IS_CONTAINER(pw)) {
        GList *pl = gtk_container_get_children(GTK_CONTAINER(pw));
        while (pl) {
            SetWidgetLabelLang(pl->data, text);
            pl = pl->next;
        }
        g_list_free(pl);
    }
    if (GTK_IS_LABEL(pw))
        g_object_set_data(G_OBJECT(pw), "lang", text);
}

static void
AddLangWidgets(GtkWidget * cont)
{
    int i, numLangs;
    GtkWidget *pwVbox, *pwHbox, *selLang = NULL;
#if GTK_CHECK_VERSION(3,0,0)
    pwVbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVbox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(cont), pwVbox);

    pwLangRadio1 = gtk_radio_button_new_with_label(NULL, "");
    SetWidgetLabelLang(pwLangRadio1, N_("System default"));
    pwLangRadio2 = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pwLangRadio1), "");
    SetWidgetLabelLang(pwLangRadio2, N_("Select language"));
    box_append_compat(GTK_BOX(pwVbox), pwLangRadio1, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwVbox), pwLangRadio2, FALSE, FALSE, 0);

    numLangs = 0;
    while (*aaszLang[numLangs])
        numLangs++;
    numLangs--;                 /* Don't count system default */

#define NUM_COLS 4              /* Display in 4 columns */
#if GTK_CHECK_VERSION(3,0,0)
    pwLangTable = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(pwLangTable), TRUE);
    gtk_grid_set_row_homogeneous(GTK_GRID(pwLangTable), TRUE);
#else
    pwLangTable = gtk_table_new(numLangs / NUM_COLS + 1, NUM_COLS, TRUE);
#endif

    for (i = 0; i < numLangs; i++) {
        GtkWidget *pwFlag = GetFlagWidget(aaszLang[i + 1][0], aaszLang[i + 1][1], aaszLang[i + 1][2]);
        int row = i / NUM_COLS;
        int col = i - row * NUM_COLS;
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwLangTable), pwFlag, col, row, 1, 1);
#else
        gtk_table_attach(GTK_TABLE(pwLangTable), pwFlag, col, col + 1, row, row + 1, (GtkAttachOptions) 0,
                         (GtkAttachOptions) 0, 0, 0);
#endif
        if (!StrCaseCmp(szLang, aaszLang[i + 1][1]))
            selLang = pwFlag;
    }
#if GTK_CHECK_VERSION(3,0,0)
    pwHbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwHbox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwVbox), pwHbox, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwHbox), pwLangTable, FALSE, FALSE, 20);

    if (selLang == NULL)
        defclick(0, 0, pwLangTable);
    else {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pwLangRadio2), TRUE);
        FlagClicked(selLang, 0, 0);
    }
    g_signal_connect(G_OBJECT(pwLangRadio1), "button_press_event", G_CALLBACK(defclick), pwLangTable);
    g_signal_connect(G_OBJECT(pwLangRadio2), "button_press_event", G_CALLBACK(selclick), pwLangTable);
}


static void
SetLanguage(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(w))
{
    pwLangDialog = GTKCreateDialog(NULL, DT_QUESTION, NULL, DIALOG_FLAG_MODAL, SetLangOk, NULL);

    SetWidgetLabelLang(
        gtk_dialog_get_widget_for_response(
            GTK_DIALOG(pwLangDialog), GTK_RESPONSE_CANCEL),
        N_("Cancel"));

    SetWidgetLabelLang(
        gtk_dialog_get_widget_for_response(
            GTK_DIALOG(pwLangDialog), GTK_RESPONSE_OK),
        N_("OK"));

    curSel = NULL;
    newLang = NULL;

    AddLangWidgets(DialogArea(pwLangDialog, DA_MAIN));

    GTKRunDialog(pwLangDialog);

    if (newLang)
        CommandSetLang(newLang);        /* Set new language (after dialog has closed) */
    else
        SetupLanguage(szLang);  /* If cancelled make sure language stays the same */
}


extern void
GTKLanguageDialog(void)
{
    SetLanguage(NULL, 0, NULL);
}

static void
ReportBug(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pwEvent))
{
    OpenURL("https://savannah.gnu.org/bugs/?func=additem&group=gnubg");
}

static void
HelpMenuOpen(void)
{
    GTKOpenSharkHelp(NULL);
}

static GtkActionEntry actionEntries[] = {
    { "FileMenuAction", NULL, N_("_File"), NULL, NULL, G_CALLBACK(NULL) },
    { "FileNewAction", GNUBG_STOCK_NEW, N_("_New..."), "<control>N", N_("Start new game, match, session or position"),
     G_CALLBACK(NewClicked) },
    { "FileOpenAction", GNUBG_STOCK_OPEN, N_("_Open"), "<control>O", N_("Open game, match, session or position"),
     G_CALLBACK(GTKOpen) },
    { "FileSaveAction", GNUBG_STOCK_SAVE, N_("_Save"), "<control>S", N_("Save match, session, game or position"),
     G_CALLBACK(GTKSave) },
    { "FileCommandsOpenAction", NULL, N_("Open _Commands..."), NULL, NULL, G_CALLBACK(GTKCommandsOpen) },
    { "FileMatchInfoAction", NULL, N_("Match information..."), NULL, NULL, G_CALLBACK(GTKMatchInfo) },
#if defined(WIN32)
    { "FileExitAction", NULL, N_("E_xit"), "<control>Q", NULL, CMD_ACTION_CALLBACK_FROMID(CMD_QUIT) },
#else
    { "FileExitAction", NULL, N_("_Quit"), "<control>Q", NULL, CMD_ACTION_CALLBACK_FROMID(CMD_QUIT) },
#endif

    { "EditMenuAction", NULL, N_("_Edit"), NULL, NULL, G_CALLBACK(NULL) },
    { "UndoAction", GNUBG_STOCK_UNDO, N_("_Undo"), "<control>Z", N_("Undo moves"), G_CALLBACK(GTKUndoUser) },
    { "CopyIDMenuAction", NULL, N_("_Copy ID to Clipboard"), NULL, NULL, G_CALLBACK(NULL) },
    { "CopyGNUBGIDAction", NULL, N_("SHARK ID"), "<control>C", NULL, G_CALLBACK(CopyIDs) },
    { "CopyMatchIDAction", NULL, N_("Match ID"), "<control>M", NULL, G_CALLBACK(CopyMatchID) },
    { "CopyPositionIDAction", NULL, N_("Position ID"), "<control>P", NULL, G_CALLBACK(CopyPositionID) },

    { "CopyAsMenuAction", NULL, N_("Copy as"), NULL, NULL, G_CALLBACK(NULL) },
    { "CopyPosAsAsciiAction", NULL, N_("Position as ASCII"), NULL, NULL, G_CALLBACK(CommandCopy) },
    { "CopyAsGammOnLineAction", NULL, N_("BGonline (HTML)"), NULL, NULL, G_CALLBACK(CopyAsGOL) },

    { "PasteIDAction", GNUBG_STOCK_PASTE, N_("_Paste ID"), "<control>V", NULL, G_CALLBACK(PasteIDs) },

    { "ViewMenuAction", NULL, N_("_View"), NULL, NULL, G_CALLBACK(NULL) },
    { "PanelsMenuAction", NULL, N_("_Panels"), NULL, NULL, G_CALLBACK(NULL) },

    { "RestorePanelsAction", NULL, N_("Restore panels"), NULL, NULL, G_CALLBACK(ShowAllPanels) },
    { "HidePanelsAction", NULL, N_("Hide panels"), NULL, NULL, G_CALLBACK(HideAllPanels) },

    { "ToolBarMenuAction", NULL, N_("_Toolbar"), NULL, NULL, G_CALLBACK(NULL) },
    { "HideToolBarAction", NULL, N_("_Hide Toolbar"), NULL, NULL, G_CALLBACK(HideToolbar) },
    { "ShowToolBarAction", NULL, N_("_Show Toolbar"), NULL, NULL, G_CALLBACK(ShowToolbar) },

#if defined(USE_BOARD3D)
    { "SwitchModeAction", NULL, N_("Switch to xD view"), NULL, NULL, G_CALLBACK(SwitchDisplayMode) },
#endif

    { "GameMenuAction", NULL, N_("_Game"), NULL, NULL, G_CALLBACK(NULL) },
    { "RollAction", NULL, N_("_Roll"), "<control>R", NULL, CMD_ACTION_CALLBACK_FROMID(CMD_ROLL) },
    { "FinishMoveAction", NULL, N_("_Finish move"), "<control>F", NULL, G_CALLBACK(FinishMove) },
    { "DoubleAction", GNUBG_STOCK_DOUBLE, N_("_Double"), "<control>D", N_("Double or redouble(beaver)"),
     CMD_ACTION_CALLBACK_FROMID(CMD_DOUBLE) },
    { "ResignAction", GNUBG_STOCK_RESIGN, N_("Re_sign"), NULL, N_("Resign the current game"), G_CALLBACK(GTKResign) },
    { "AcceptAction", GNUBG_STOCK_ACCEPT, N_("_Accept"), NULL,
     N_("Take the offered cube or accept the offered resignation"), CMD_ACTION_CALLBACK_FROMID(CMD_ACCEPT) },
    { "RejectAction", GNUBG_STOCK_REJECT, N_("Re_ject"), NULL,
     N_("Drop the offered cube or decline the offered resignation"), CMD_ACTION_CALLBACK_FROMID(CMD_REJECT) },
    { "PlayComputerTurnAction", NULL, N_("Play computer turn"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_PLAY) },
    { "EndGameAction", GNUBG_STOCK_END_GAME, N_("_End Game"), "<control>G", N_("Let the computer end the game"),
     CMD_ACTION_CALLBACK_FROMID(CMD_END_GAME) },
    { "SwapPlayersAction", NULL, N_("Swap players"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_SWAP_PLAYERS) },
    { "SetCubeAction", NULL, N_("Set cube..."), NULL, NULL, G_CALLBACK(GTKSetCube) },
    { "SetDiceAction", NULL, N_("Set _dice..."), NULL, NULL, G_CALLBACK(GTKSetDice) },

    { "SetTurnMenuAction", NULL, N_("Set _turn"), NULL, NULL, G_CALLBACK(NULL) },

    { "ClearTurnAction", NULL, N_("Clear turn"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CLEAR_TURN) },

    { "AnalyseMenuAction", NULL, N_("_Analyse"), NULL, NULL, G_CALLBACK(NULL) },
    { "EvaluateAction", NULL, N_("_Evaluate"), "<control>E", NULL, CMD_ACTION_CALLBACK_FROMID(CMD_EVAL) },
    { "HintAction", GNUBG_STOCK_HINT, N_("_Hint"), "<control>H", N_("Show the best moves or cube action"),
     CMD_ACTION_CALLBACK_FROMID(CMD_HINT) },
    { "RolloutAction", NULL, N_("_Rollout position"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_ROLLOUT) },
    { "AnalyseMoveAction", NULL, N_("Analyse move"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_MOVE) },
    { "AnalyseGameAction", NULL, N_("Analyse game"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_GAME) },
    { "AnalyseMatchAction", NULL, N_("Analyse match or session"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_MATCH) },

    { "ClearAnalysisMenuAction", NULL, N_("Clear analysis"), NULL, NULL, G_CALLBACK(NULL) },
    { "ClearAnalysisMoveAction", GNUBG_STOCK_CLEAR, N_("Move"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_CLEAR_MOVE) },
    { "ClearAnalysisGameAction", GNUBG_STOCK_CLEAR, N_("_Game"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_CLEAR_GAME) },
    { "ClearAnalysisMatchOrSessionAction", GNUBG_STOCK_CLEAR, N_("_Match or session"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_CLEAR_MATCH) },

    { "CMarkMenuAction", NULL, N_("CMark"), NULL, NULL, G_CALLBACK(NULL) },
    { "CMarkCubeMenuAction", NULL, N_("Cube"), NULL, NULL, G_CALLBACK(NULL) },
    { "CMarkCubeClearAction", NULL, N_("Clear"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_CUBE_CLEAR) },
    { "CMarkCubeShowAction", NULL, N_("Show"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_CUBE_SHOW) },
    { "CMarkMoveMenuAction", NULL, N_("Move"), NULL, NULL, G_CALLBACK(NULL) },
    { "CMarkMoveClearAction", NULL, N_("Clear"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_MOVE_CLEAR) },
    { "CMarkMoveShowAction", NULL, N_("Show"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_MOVE_SHOW) },
    { "CMarkGameMenuAction", NULL, N_("Game"), NULL, NULL, G_CALLBACK(NULL) },
    { "CMarkGameClearAction", NULL, N_("Clear"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_GAME_CLEAR) },
    { "CMarkGameShowAction", NULL, N_("Show"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_GAME_SHOW) },
    { "CMarkMatchMenuAction", NULL, N_("Match"), NULL, NULL, G_CALLBACK(NULL) },
    { "CMarkMatchClearAction", NULL, N_("Clear"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_MATCH_CLEAR) },
    { "CMarkMatchShowAction", NULL, N_("Show"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_CMARK_MATCH_SHOW) },

    { "RolloutMenuAction", NULL, N_("Rollout"), NULL, NULL, G_CALLBACK(NULL) },
    { "RolloutCubeAction", NULL, N_("Cube"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_ROLLOUT_CUBE) },
    { "RolloutMoveAction", NULL, N_("CMarked from Move"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_ROLLOUT_MOVE) },
    { "RolloutGameAction", NULL, N_("CMarked from Game"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_ROLLOUT_GAME) },
    { "RolloutMatchAction", NULL, N_("CMarked from Match"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_ANALYSE_ROLLOUT_MATCH) },
    { "AnalyseCurrentAction", GNUBG_STOCK_EXECUTE, N_("Analyse"), NULL,
     N_("Analyse current match (set default behavior in Settings -> Analysis)"), G_CALLBACK(GTKAnalyzeCurrent) },
    { "AnalyseFileAction", GNUBG_STOCK_DIRECTORY, N_("Analyse File"), NULL,
     N_("Analyze match from file (set default behaviour in Settings -> Analysis -> Analysis Buttons)"),
     G_CALLBACK(GTKAnalyzeFile) },
    { "BatchAnalyseAction", NULL, N_("Batch analyse..."), NULL, NULL, G_CALLBACK(GTKBatchAnalyse) },
    { "MatchOrSessionStatsAction", NULL, N_("Game Review"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_STATISTICS_MATCH) },
    { "AddMatchOrSessionStatsToDBAction", GNUBG_STOCK_ADD, N_("Add match or session to database"), NULL, NULL,
     G_CALLBACK(GtkRelationalAddMatch) },
    { "ShowRecordsAction", NULL, N_("Show Records"), NULL, NULL, G_CALLBACK(GtkShowRelational) },
    { "PlotHistoryAction", NULL, N_("Plot History"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_HISTORY) },
    { "DistributionOfRollsAction", NULL, N_("Distribution of rolls"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_ROLLS) },
    { "TemperatureMapAction", NULL, N_("Temperature Map"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_TEMPERATURE_MAP) },
    { "TemperatureMapCubeAction", NULL, N_("Temperature Map (cube decision)"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_TEMPERATURE_MAP_CUBE) },
    { "ScoreMapCubeAction", NULL, N_("ScoreMap (cube decision)"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_SCORE_MAP_CUBE) },
    { "ScoreMapMoveAction", NULL, N_("ScoreMap (move decision)"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_SCORE_MAP_MOVE) },
    { "RaceTheoryAction", NULL, N_("_Race Theory"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_KLEINMAN) },
    { "MarketWindowAction", NULL, N_("_Market window"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_MARKETWINDOW) },
    { "MatchEquityTableAction", NULL, N_("M_atch equity table"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_MATCHEQUITYTABLE) },
    { "EvaluationSpeedAction", NULL, N_("Evaluation speed"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_CALIBRATION) },

    { "SettingsMenuAction", NULL, N_("_Settings"), NULL, NULL, G_CALLBACK(NULL) },
    { "SettingsAnalysisAction", NULL, N_("_Analysis..."), NULL, NULL, G_CALLBACK(SetAnalysis) },
    { "SettingsBoardAppearanceAction", NULL, N_("_Board Appearance..."), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SET_APPEARANCE) },
    { "SettingsExportAction", NULL, N_("E_xport..."), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_EXPORT) },
    { "SettingsPlayersAction", NULL, N_("_Players..."), NULL, NULL, G_CALLBACK(SetPlayers) },
    { "SettingsRolloutsAction", NULL, N_("_Rollouts..."), NULL, NULL, G_CALLBACK(SetRollouts) },
    { "SettingsOptionsAction", NULL, N_("_Options..."), NULL, NULL, G_CALLBACK(SetNewSettings) },
    { "SettingsLanguageAction", NULL, N_("_Language..."), NULL, NULL, G_CALLBACK(SetLanguage) },

    { "GoMenuAction", NULL, N_("G_o"), NULL, NULL, G_CALLBACK(NULL) },
    { "GoPreviousMarkedMoveAction", GNUBG_STOCK_GO_PREV_MARKED, N_("Previous marked move"), "<shift><control>Page_Up",
     N_("Go to Previous Marked"), CMD_ACTION_CALLBACK_FROMID(CMD_PREV_MARKED) },
    { "GoPreviousCMarkedMoveAction", GNUBG_STOCK_GO_PREV_CMARKED, N_("Previous cmarked move"), "<shift>Page_Up",
     N_("Go to Previous CMarked"),
     CMD_ACTION_CALLBACK_FROMID(CMD_PREV_CMARKED) },
    { "GoPreviousRollAction", GNUBG_STOCK_GO_PREV, N_("Previous rol_l"), "Page_Up", N_("Go to Previous Roll"),
     CMD_ACTION_CALLBACK_FROMID(CMD_PREV_ROLL) },
    { "GoPreviousGameAction", GNUBG_STOCK_GO_PREV_GAME, N_("Pre_vious game"), "<control>Page_Up",
     N_("Go to Previous Game"),
     CMD_ACTION_CALLBACK_FROMID(CMD_PREV_GAME) },
    { "GoNextGameAction", GNUBG_STOCK_GO_NEXT_GAME, N_("Next _game"), "<control>Page_Down", N_("Go to Next Game"),
     CMD_ACTION_CALLBACK_FROMID(CMD_NEXT_GAME) },
    { "GoNextRollAction", GNUBG_STOCK_GO_NEXT, N_("Next _roll"), "Page_Down", N_("Go to Next Roll"),
     CMD_ACTION_CALLBACK_FROMID(CMD_NEXT_ROLL) },
    { "GoNextCMarkedMoveAction", GNUBG_STOCK_GO_NEXT_CMARKED, N_("Next cmarked move"), "<shift>Page_Down",
     N_("Go to Next CMarked"),
     CMD_ACTION_CALLBACK_FROMID(CMD_NEXT_CMARKED) },
    { "GoNextMarkedMoveAction", GNUBG_STOCK_GO_NEXT_MARKED, N_("Next marked move"), "<shift><control>Page_Down",
     N_("Go to Next Marked"),
     CMD_ACTION_CALLBACK_FROMID(CMD_NEXT_MARKED) },

    { "HelpMenuAction", NULL, N_("_Help"), NULL, NULL, G_CALLBACK(NULL) },
    { "HelpCommandsAction", NULL, N_("_Commands"), NULL, NULL, CMD_ACTION_CALLBACK_FROMID(CMD_HELP) },
    { "HelpManualAllAboutAction", NULL, N_("Shark _Help"), NULL, NULL, G_CALLBACK(HelpMenuOpen) },
    { "HelpAboutGNUBGAction", GNUBG_STOCK_ABOUT, N_("_About SHARK"), NULL, NULL,
     CMD_ACTION_CALLBACK_FROMID(CMD_SHOW_VERSION) }
};

static GtkToggleActionEntry toggleActionEntries[] = {
    { "EditPositionAction", GNUBG_STOCK_EDIT, N_("_Edit Position"), NULL, N_("Toggle Edit Mode"), G_CALLBACK(ToggleEdit),
     FALSE },

    { "PanelGameRecordAction", NULL, N_("_Game record"), NULL, NULL, GENERIC_TOGGLE_CALLBACK_FROMID(TOGGLE_GAMELIST), FALSE },  /* TOGGLE */
    { "PanelAnalysisAction", NULL, N_("_Analysis"), NULL, NULL, GENERIC_TOGGLE_CALLBACK_FROMID(TOGGLE_ANALYSIS), FALSE },       /* TOGGLE */
    { "PanelCommentaryAction", NULL, N_("_Commentary"), NULL, NULL, GENERIC_TOGGLE_CALLBACK_FROMID(TOGGLE_COMMENTARY), FALSE }, /* TOGGLE */
    { "PanelMessageAction", NULL, N_("_Message"), NULL, NULL, GENERIC_TOGGLE_CALLBACK_FROMID(TOGGLE_MESSAGE), FALSE },  /* TOGGLE */
    { "PanelTheoryAction", NULL, N_("_Theory"), NULL, NULL, GENERIC_TOGGLE_CALLBACK_FROMID(TOGGLE_THEORY), FALSE },     /* TOGGLE */
    { "PanelCommandAction", NULL, N_("Command"), NULL, NULL, GENERIC_TOGGLE_CALLBACK_FROMID(TOGGLE_COMMAND), FALSE },   /* TOGGLE */

    { "DockPanelsAction", NULL, N_("_Dock panels"), NULL, NULL, G_CALLBACK(ToggleDockPanels), FALSE },
    { "ShowIDStatusBarAction", NULL, N_("Show _ID in status bar"), NULL, NULL, G_CALLBACK(ToggleShowingIDs), FALSE },   /* TOGGLE */
    { "FullScreenAction", NULL, N_("Full screen"), "F11", NULL, G_CALLBACK(DoFullScreenMode), FALSE },  /* TOGGLE */
    { "PlayClockwiseAction", NULL, N_("Play _Clockwise"), NULL, N_("Reverse direction of play"), G_CALLBACK(ToggleClockwise), FALSE }   /* TOGGLE */
};

static GtkRadioActionEntry toolbarRadioActionEntries[] = {
    { "IconsOnlyToolBarAction", NULL, N_("_Icons only"), NULL, NULL, VIEW_TOOLBAR_ICONSONLY },
    { "TextOnlyToolBarAction", NULL, N_("_Text only"), NULL, NULL, VIEW_TOOLBAR_TEXTONLY },
    { "BothToolBarAction", NULL, N_("_Both"), NULL, NULL, VIEW_TOOLBAR_BOTH }
};

static GtkRadioActionEntry setTurnRadioActionEntries[] = {
    { "SetTurnPlayer0Action", NULL, "0", NULL, NULL, CMD_SET_TURN_0 },
    { "SetTurnPlayer1Action", NULL, "1", NULL, NULL, CMD_SET_TURN_1 },
};

static void
Stop(GtkWidget *pw, gpointer UNUSED(unused))
{
    if (automaticTask)
        fStopRequest = TRUE;    /* a match between computers: pause it after the current move (one click) */
    else if (!GTKShowWarning(WARN_STOP, pw))
        return;

    MT_SafeSet(&fInterrupt, TRUE);
#if defined(USE_BOARD3D)
    {
        BoardData *bd = BOARD(pwBoard)->board_data;
        if (display_is_3d(bd->rd)) {
            StopIdle3d(bd, bd->bd3d);
        }
    }
#endif
    gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput, _("Process interrupted"));
}

static gboolean
StopAnyAnimations(void)
{
#if defined(USE_BOARD3D)
    BoardData *bd = BOARD(pwBoard)->board_data;

    if (display_is_3d(bd->rd)) {
        if (Animating3d(bd->bd3d)) {
            StopIdle3d(bd, bd->bd3d);
            return TRUE;
        }
    } else
#endif
    if (!animation_finished) {
        MT_SafeSet(&fInterrupt, TRUE);
        return TRUE;
    }
    return FALSE;
}

static GtkWidget *pwHomeButton = NULL, *pwSettingsButton = NULL;
static guint nHomeWait = 0;
static GtkWidget *pwLeftAction = NULL;  /* the left-menu button clicked while the computers were playing */
static void LeftMenuToStartClicked(GtkWidget * pw, gpointer p);

/* Home was clicked while a match between computers runs: the match is paused (the same as Stop) and, when it has
 * stopped, the normal "Leave this match?" question is asked. */
static gboolean
HomeAfterStop(gpointer UNUSED(p))
{
    if (automaticTask || fComputing)
        return TRUE;            /* still finishing the current move */
    nHomeWait = 0;
    if (!automaticTask) {
        /* the match ended (or was paused) by itself: no Stop flag may stay behind, "new match" refuses while one is set */
        fStopRequest = FALSE;
        MT_SafeSet(&fInterrupt, FALSE);
    }
    /* the match between computers is over for good once stopped: Home leaves it without a question, Settings opens
     * over the stopped match */
    if (pwLeftAction == pwHomeButton)
        LeftMenuToStartClicked(NULL, NULL);
    else if (pwLeftAction == pwSettingsButton)
        gtk_button_clicked(GTK_BUTTON(pwSettingsButton));
    pwLeftAction = NULL;
    return FALSE;
}

static void
HomeDuringMatch(GtkWidget * pwWhich)
{
    if (nHomeWait)
        return;
    pwLeftAction = pwWhich;
    fStopRequest = TRUE;
    MT_SafeSet(&fInterrupt, TRUE);
    gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput, _("Process interrupted"));
    nHomeWait = g_timeout_add(100, HomeAfterStop, NULL);
}

static gboolean
StopNotButton(GtkWidget * UNUSED(pw), GdkEvent * event, gpointer UNUSED(unused))
{                               /* Interrupt any animations or show message in status bar */
    /* the input is grabbed by Stop while the computers play: a click on Home (its window, found from the event) is
     * the one other click that works */
    if (automaticTask && pwHomeButton && pwSettingsButton && event && event->type == GDK_BUTTON_PRESS && event->button.window) {
        gpointer w = NULL;

        gdk_window_get_user_data(event->button.window, &w);
        if (w && (w == (gpointer) pwHomeButton || w == (gpointer) pwSettingsButton)) {
            HomeDuringMatch(GTK_WIDGET(w));
            return TRUE;
        }
    }

    /* A match between computers: a click anywhere else (the left menu, the board) must not stop the match -- an
     * interrupted animation ends the automatic play and leaves the board waiting for a Roll.  Only the Stop button
     * pauses it. */
    if (automaticTask || !StopAnyAnimations())
        gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput,
                           _("Click the red Stop button at the bottom right to interrupt the current process"));
    return TRUE;
}

static void
FileDragDropped(GtkWidget * UNUSED(widget), GdkDragContext * UNUSED(drag_context),
                gint UNUSED(x), gint UNUSED(y), GtkSelectionData * data, guint UNUSED(info), guint UNUSED(time))
{
    gchar **list;
    list = g_uri_list_extract_uris((const gchar *) gtk_selection_data_get_data(data));

    if (list[0]) {
        char *next, *file, *quoted;
        char *uri = (char *) list[0];
        if (StrNCaseCmp("file:", uri, 5) != 0) {
            outputerrf(_("Only local files supported in dnd"));
            g_strfreev(list);
            return;
        }

        file = g_filename_from_uri(uri, NULL, NULL);

        if (!file) {
            outputerrf(_("Failed to parse uri"));
            g_strfreev(list);
            return;
        }

        next = strchr(file, '\r');
        if (next)
            *next = 0;
        quoted = g_strdup_printf("\"%s\"", file);
        CommandImportAuto(quoted);
        g_free(quoted);
        g_free(file);
    }

    if (list)
        g_strfreev(list);
}


static gboolean
ContextMenu(GtkWidget * UNUSED(widget), GdkEventButton * event, GtkWidget * menu)
{
    if (event->type != GDK_BUTTON_PRESS || event->button != 3)
        return FALSE;

#if GTK_CHECK_VERSION(3,22,0)
    gtk_menu_popup_at_pointer(GTK_MENU(menu), (GdkEvent *)event);
#else
    gtk_menu_popup(GTK_MENU(menu), NULL, NULL, NULL, NULL, event->button, event->time);
#endif

    return TRUE;
}

#if GTK_CHECK_VERSION(3,0,0)
/* New interface, step 2a: one button of the dark left menu. The button is tied to an existing
 * menu action (so it does exactly what the menu item does and stays in sync with it). */
static GtkWidget *
LeftMenuButton(GtkActionGroup * action_group, const char *label, const char *actionName, gboolean toggle)
{
    GtkWidget *button = toggle ? gtk_toggle_button_new_with_label(label) : gtk_button_new_with_label(label);
    GtkAction *action = actionName ? gtk_action_group_get_action(action_group, actionName) : NULL;

    gtk_button_set_relief(GTK_BUTTON(button), GTK_RELIEF_NONE);
    gtk_widget_set_halign(gtk_bin_get_child(GTK_BIN(button)), GTK_ALIGN_START);
    gtk_widget_set_can_focus(button, FALSE);
    if (action) {
        gtk_activatable_set_use_action_appearance(GTK_ACTIVATABLE(button), FALSE);
        gtk_activatable_set_related_action(GTK_ACTIVATABLE(button), action);
    }
    return button;
}

/* UI step 2c / right panel redesign: the right panel is ONE piece (game record on top, analysis below)
 * that can be collapsed with the Panel button in the toolbar. */
GtkWidget *pwPanelPane = NULL;  /* the whole right pane (parent of pwPanelVbox) */

extern void
GTKSetPanelPaneOpen(int f)
{
    if (pwPanelPane)
        gtk_widget_set_visible(pwPanelPane, f);
    if (pwToolbar)
        ToolbarSetPanelToggle(pwToolbar, f);
}

static void LeftMenuToStartClicked(GtkWidget * pw, gpointer p);
static GtkActionGroup *pagMainActions;  /* (defined with the start screen below) */

/* ---- quick settings in the left menu (new interface) ----
 * Switches that follow the program settings (both ways): the player changes them during the match
 * without opening the Settings dialog.  In the analysis layout the whole left menu is hidden. */
static GtkWidget *pwLeftMenu = NULL;
static GtkWidget *pwQsSound, *pwQsAutoRoll, *pwQsConfirm, *pwQsPips, *pwQsRotate, *pwQsAnim;
static gboolean fQsSync = FALSE;
static GuiShowPips lastShowPips = GUI_SHOW_PIPS_EPC;    /* what "Pip counts: on" brings back */

/* the setting command (without the on/off) is the data of the switch */
static gboolean
QuickSwitchToggled(GtkSwitch * sw, gboolean state, gpointer data)
{
    if (!fQsSync) {
        gchar *cmd = g_strdup_printf("%s %s", (const char *) data, state ? "on" : "off");

        UserCommand(cmd);
        g_free(cmd);
        UserCommand("save settings");
    }
    gtk_switch_set_state(sw, state);
    return TRUE;
}

static gboolean
QuickPipsToggled(GtkSwitch * sw, gboolean state, gpointer UNUSED(p))
{
    if (!fQsSync) {
        const char *aszMode[N_GUI_SHOW_PIPS] = { "none", "pips", "epc", "wastage" };
        gchar *cmd = g_strdup_printf("set gui showpips %s", state ? aszMode[lastShowPips] : "none");

        UserCommand(cmd);
        g_free(cmd);
        UserCommand("save settings");
    }
    gtk_switch_set_state(sw, state);
    return TRUE;
}

/* animation: 0 = off, 1 = normal (speed 4 = 16 ms a step), 2 = fast (5 = 8 ms), 3 = very fast (6 = 4 ms) */
static void
QuickAnimChanged(GtkComboBox * cb, gpointer UNUSED(p))
{
    int i = gtk_combo_box_get_active(cb);
    const char *aszSpeed[4] = { "", "4", "5", "6" };
    gchar *cmd;

    if (fQsSync || i < 0)
        return;
    if (i == 0)
        UserCommand("set gui animation none");
    else {
        UserCommand("set gui animation slide");
        cmd = g_strdup_printf("set gui animation speed %s", aszSpeed[i]);
        UserCommand(cmd);
        g_free(cmd);
    }
    UserCommand("save settings");
}

extern void
GTKQuickSettingsSync(void)
{
    int iAnim = animGUI == ANIMATE_NONE ? 0 : (nGUIAnimSpeed >= 6 ? 3 : (nGUIAnimSpeed == 5 ? 2 : 1));

    if (!pwQsSound)
        return;
    if (gui_show_pips != GUI_SHOW_PIPS_NONE)
        lastShowPips = gui_show_pips;
    fQsSync = TRUE;
    gtk_switch_set_active(GTK_SWITCH(pwQsSound), fSound != 0);
    gtk_switch_set_active(GTK_SWITCH(pwQsAutoRoll), fAutoRoll != 0);
    gtk_switch_set_active(GTK_SWITCH(pwQsConfirm), fGUIAutoConfirm != 0);
    gtk_switch_set_active(GTK_SWITCH(pwQsPips), gui_show_pips != GUI_SHOW_PIPS_NONE);
    gtk_switch_set_active(GTK_SWITCH(pwQsRotate), fClockwise != 0);
    gtk_combo_box_set_active(GTK_COMBO_BOX(pwQsAnim), iAnim);
    fQsSync = FALSE;
}

/* the small line icon of a quick setting, drawn here (no icon theme needed): 0 sound, 1 die, 2 check, 3 pips,
 * 4 rotate, 5 play */
static gboolean
QuickIconDraw(GtkWidget * UNUSED(w), cairo_t * cr, gpointer data)
{
    int kind = GPOINTER_TO_INT(data);

    cairo_set_source_rgb(cr, 0.498, 0.698, 0.910);      /* #7FB2E8 */
    cairo_set_line_width(cr, 1.8);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    switch (kind) {
    case 0:                    /* speaker with two waves */
        cairo_move_to(cr, 3, 9);
        cairo_line_to(cr, 7, 9);
        cairo_line_to(cr, 12, 4.5);
        cairo_line_to(cr, 12, 19.5);
        cairo_line_to(cr, 7, 15);
        cairo_line_to(cr, 3, 15);
        cairo_close_path(cr);
        cairo_stroke(cr);
        cairo_arc(cr, 12, 12, 5, -0.9, 0.9);
        cairo_stroke(cr);
        cairo_arc(cr, 12, 12, 9, -0.8, 0.8);
        cairo_stroke(cr);
        break;
    case 1:                    /* die */
        cairo_new_sub_path(cr);
        cairo_arc(cr, 17, 7, 4, -G_PI / 2, 0);
        cairo_arc(cr, 17, 17, 4, 0, G_PI / 2);
        cairo_arc(cr, 7, 17, 4, G_PI / 2, G_PI);
        cairo_arc(cr, 7, 7, 4, G_PI, 3 * G_PI / 2);
        cairo_close_path(cr);
        cairo_stroke(cr);
        cairo_arc(cr, 8.5, 8.5, 1.5, 0, 2 * G_PI);
        cairo_fill(cr);
        cairo_arc(cr, 12, 12, 1.5, 0, 2 * G_PI);
        cairo_fill(cr);
        cairo_arc(cr, 15.5, 15.5, 1.5, 0, 2 * G_PI);
        cairo_fill(cr);
        break;
    case 2:                    /* tick in a circle */
        cairo_arc(cr, 12, 12, 9, 0, 2 * G_PI);
        cairo_stroke(cr);
        cairo_move_to(cr, 7.5, 12.5);
        cairo_line_to(cr, 10.5, 15.5);
        cairo_line_to(cr, 16.5, 8.5);
        cairo_stroke(cr);
        break;
    case 3:                    /* the pip sign */
        cairo_move_to(cr, 9, 4);
        cairo_line_to(cr, 8, 20);
        cairo_move_to(cr, 16, 4);
        cairo_line_to(cr, 15, 20);
        cairo_move_to(cr, 4, 9);
        cairo_line_to(cr, 20, 9);
        cairo_move_to(cr, 3.5, 15);
        cairo_line_to(cr, 19.5, 15);
        cairo_stroke(cr);
        break;
    case 4:                    /* circular arrow */
        cairo_arc(cr, 12, 12, 8, 0.2 * G_PI, 1.7 * G_PI);
        cairo_stroke(cr);
        cairo_move_to(cr, 16.7 - 5 * 0.809 + 3.5 * -0.588, 5.5 - 5 * 0.588 + 3.5 * 0.809);
        cairo_line_to(cr, 16.7, 5.5);
        cairo_line_to(cr, 16.7 - 5 * 0.809 - 3.5 * -0.588, 5.5 - 5 * 0.588 - 3.5 * 0.809);
        cairo_stroke(cr);
        break;
    default:                   /* play */
        cairo_arc(cr, 12, 12, 9, 0, 2 * G_PI);
        cairo_stroke(cr);
        cairo_move_to(cr, 10, 8);
        cairo_line_to(cr, 16, 12);
        cairo_line_to(cr, 10, 16);
        cairo_close_path(cr);
        cairo_fill(cr);
        break;
    }
    return FALSE;
}

/* one row: icon, the label (a two word label on two lines when asked) and the switch on the right */
static GtkWidget *
QuickRow(GtkWidget * menu, int icon, const char *label, gboolean fTwoLines, const char *tooltip, GtkWidget * control)
{
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    GtkWidget *ic = gtk_drawing_area_new();
    gchar *text = g_strdup(label);
    GtkWidget *lab;

    if (fTwoLines)
        g_strdelimit(text, " ", '\n');
    lab = gtk_label_new(text);
    g_free(text);
    gtk_style_context_add_class(gtk_widget_get_style_context(lab), "gnubg-qs-label");
    gtk_widget_set_size_request(ic, 24, 24);
    gtk_widget_set_valign(ic, GTK_ALIGN_CENTER);
    g_signal_connect(ic, "draw", G_CALLBACK(QuickIconDraw), GINT_TO_POINTER(icon));
    gtk_widget_set_halign(lab, GTK_ALIGN_START);
    gtk_label_set_justify(GTK_LABEL(lab), GTK_JUSTIFY_LEFT);
    gtk_box_pack_start(GTK_BOX(row), ic, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), lab, TRUE, TRUE, 0);
    if (control) {
        gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
        gtk_box_pack_end(GTK_BOX(row), control, FALSE, FALSE, 0);
    }
    gtk_widget_set_size_request(row, -1, 54);
    gtk_widget_set_margin_start(row, 14);
    gtk_widget_set_margin_end(row, 4);
    gtk_widget_set_margin_top(row, 4);
    gtk_widget_set_margin_bottom(row, 4);
    gtk_widget_set_tooltip_text(row, tooltip);
    box_append_compat(GTK_BOX(menu), row, FALSE, FALSE, 0);
    return control;
}

static GtkWidget *
QuickSwitch(GtkWidget * menu, int icon, const char *label, gboolean fTwoLines, const char *tooltip, const char *szCmd)
{
    GtkWidget *sw = gtk_switch_new();

    g_signal_connect(sw, "state-set", G_CALLBACK(QuickSwitchToggled), (gpointer) szCmd);
    return QuickRow(menu, icon, label, fTwoLines, tooltip, sw);
}

/* ---- the left menu can be closed (a handle on its right side) ---- */
int fGUILeftMenu = TRUE;        /* (set gui leftmenu) TRUE = open */

/* Main window title: "SHARK", "SHARK (file)", and " - developer mode" while developer mode is on */
extern void
GTKUpdateMainTitle(const char *szFile)
{
    static char *szName = NULL;
    gchar *title;

    if (szFile) {
        g_free(szName);
        szName = g_strdup(szFile);
    }
    title = g_strdup_printf("%s%s%s%s%s", "SHARK", szName ? " (" : "", szName ? szName : "", szName ? ")" : "",
                            fGUIDeveloper ? " - developer mode" : "");
    if (pwMain)
        gtk_window_set_title(GTK_WINDOW(pwMain), title);
    g_free(title);
}

/* The classic menu bar: hidden unless developer mode is on (Ctrl+Shift+F11; "set gui classicmenu" shows it alone) */
int fGUIClassicMenu = FALSE;
/* Developer mode: the Developer card of Settings > Advanced (the old Options window with every setting that is not
 * meant for normal users) is shown (set gui developer, Ctrl+Shift+F11) */
int fGUIDeveloper = FALSE;
/* Undo takes back one checker move at a time (set gui undostep); otherwise all the moves of the turn at once */
int fGUIUndoStep = FALSE;
char szGUIFavouriteBoards[512] = "";
static GtkWidget *pwMenuHandle = NULL;

static void
ClassicMenuShown(GtkWidget * pw, gpointer UNUSED(p))
{
    if (!fGUIClassicMenu)
        gtk_widget_hide(pw);
}

static gboolean
DeveloperAccel(GtkAccelGroup * UNUSED(ag), GObject * UNUSED(obj), guint UNUSED(key), GdkModifierType UNUSED(mod),
               gpointer UNUSED(p))
{
    /* one switch: developer mode = the Developer card in Settings > Advanced + the classic menu bar (not saved) */
    int fOn = !fGUIDeveloper;

    UserCommand(fOn ? "set gui developer on" : "set gui developer off");
    UserCommand(fOn ? "set gui classicmenu on" : "set gui classicmenu off");
    return TRUE;
}

static void
GTKClassicMenuSync(void)
{
    if (pwMenuHandle)
        gtk_widget_set_visible(pwMenuHandle, fGUIClassicMenu != 0);
}
static GtkWidget *pwLeftHolder = NULL, *pwLeftHandle = NULL;
static int fReviewMode = FALSE;
static int fReviewUnsaved = FALSE;      /* review of a finished match that was played here and not saved yet */

static int fLeftMenuLocked = FALSE;     /* a match without a human player is running: only Stop is wanted */

static void
LeftMenuApply(void)
{
    if (!pwLeftMenu)
        return;
    gtk_widget_set_visible(pwLeftMenu, fGUILeftMenu != 0 && !fLeftMenuLocked);
    if (pwLeftHandle)
        gtk_widget_set_visible(pwLeftHandle, !fLeftMenuLocked);
    gtk_button_set_label(GTK_BUTTON(pwLeftHandle), fGUILeftMenu ? "\xE2\x80\xB9" : "\xE2\x80\xBA");  /* < or > */
    gtk_widget_set_tooltip_text(pwLeftHandle, fGUILeftMenu ? _("Close the left panel") : _("Open the left panel"));
    /* the board takes the freed (or gives back the used) width: lay out and repaint everything, or the old picture
     * of the menu stays behind the player cards */
    if (pwBoard)
        gtk_widget_queue_resize(pwBoard);
    if (pwMain)
        gtk_widget_queue_draw(pwMain);
}

/* TRUE in the analysis layout (match over or a file opened) */
extern int
GTKInReviewMode(void)
{
    return fReviewMode;
}

extern void
GTKLeftMenuLock(int f)
{
    if (fLeftMenuLocked == (f != 0))
        return;
    fLeftMenuLocked = (f != 0);
    LeftMenuApply();
}

static void
LeftHandleClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    if (fLeftMenuLocked)
        return;
    UserCommand(fGUILeftMenu ? "set gui leftmenu off" : "set gui leftmenu on");
    UserCommand("save settings");
}

extern void
GTKLeftMenuSync(void)
{
    LeftMenuApply();
}

static GtkWidget *
CreateLeftMenu(GtkActionGroup * action_group)
{
    GtkWidget *menu = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *button, *caption;

    gtk_style_context_add_class(gtk_widget_get_style_context(menu), "gnubg-leftmenu");
    gtk_widget_set_size_request(menu, 190, -1);
    pwLeftMenu = menu;

    /* Home at the top, big and in the middle, under it a thin line; Settings at the bottom the same way, with a
     * line above it; the quick settings between them */
    button = LeftMenuButton(action_group, _("Home"), NULL, FALSE);
    g_signal_connect(button, "clicked", G_CALLBACK(LeftMenuToStartClicked), NULL);
    pwHomeButton = button;
    gtk_widget_set_tooltip_text(button, _("Back to the start screen"));
    gtk_widget_set_halign(gtk_bin_get_child(GTK_BIN(button)), GTK_ALIGN_CENTER);
    gtk_style_context_add_class(gtk_widget_get_style_context(button), "gnubg-leftbig");
    gtk_widget_set_margin_top(button, 14);
    box_append_compat(GTK_BOX(menu), button, FALSE, FALSE, 0);
    {
        GtkWidget *line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

        gtk_style_context_add_class(gtk_widget_get_style_context(line), "gnubg-leftline");
        gtk_widget_set_margin_start(line, 4);
        gtk_widget_set_margin_end(line, 4);
        gtk_widget_set_margin_top(line, 10);
        box_append_compat(GTK_BOX(menu), line, FALSE, FALSE, 0);
    }
    /* Settings: the Settings dialog; packed from the bottom, so the line above it is packed after it */
    {
        GtkWidget *bSettings = LeftMenuButton(action_group, _("Settings"), "SettingsOptionsAction", FALSE);
        GtkWidget *line = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

        pwSettingsButton = bSettings;
        gtk_widget_set_halign(gtk_bin_get_child(GTK_BIN(bSettings)), GTK_ALIGN_CENTER);
        gtk_style_context_add_class(gtk_widget_get_style_context(bSettings), "gnubg-leftbig");
        gtk_widget_set_margin_bottom(bSettings, 14);
        gtk_box_pack_end(GTK_BOX(menu), bSettings, FALSE, FALSE, 0);
        gtk_style_context_add_class(gtk_widget_get_style_context(line), "gnubg-leftline");
        gtk_widget_set_margin_start(line, 4);
        gtk_widget_set_margin_end(line, 4);
        gtk_widget_set_margin_bottom(line, 4);
        gtk_box_pack_end(GTK_BOX(menu), line, FALSE, FALSE, 0);
    }

    /* quick settings, under the line below Home */
    caption = gtk_label_new(_("QUICK SETTINGS"));
    gtk_widget_set_halign(caption, GTK_ALIGN_START);
    gtk_widget_set_margin_start(caption, 14);
    gtk_widget_set_margin_top(caption, 120);
    gtk_widget_set_margin_bottom(caption, 4);
    gtk_style_context_add_class(gtk_widget_get_style_context(caption), "gnubg-leftmenu-caption");
    box_append_compat(GTK_BOX(menu), caption, FALSE, FALSE, 0);

    pwQsSound = QuickSwitch(menu, 0, _("Sound"), FALSE, _("All sounds on or off"), "set sound enable");
    pwQsAutoRoll = QuickSwitch(menu, 1, _("Auto Roll"), FALSE,
                               _("On: your dice are always rolled for you (you cannot double first). "
                                 "Off: you roll with the Roll button when you may double; otherwise the "
                                 "dice are rolled for you."), "set automatic roll");
    pwQsConfirm = QuickSwitch(menu, 2, _("Auto confirm"), TRUE,
                              _("Play a complete move without clicking the dice"), "set gui autoconfirm");
    pwQsPips = gtk_switch_new();
    g_signal_connect(pwQsPips, "state-set", G_CALLBACK(QuickPipsToggled), NULL);
    QuickRow(menu, 3, _("Pip counts"), FALSE, _("Show the pip counts on the bar"), pwQsPips);
    pwQsRotate = QuickSwitch(menu, 4, _("Rotate board"), TRUE, _("Play the other way round: the board is mirrored"),
                             "set clockwise");

    /* animation: the label row, and the box under it */
    pwQsAnim = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwQsAnim), _("Off"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwQsAnim), _("Normal"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwQsAnim), _("Fast"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwQsAnim), _("Very fast"));
    g_signal_connect(pwQsAnim, "changed", G_CALLBACK(QuickAnimChanged), NULL);
    QuickRow(menu, 5, _("Animation"), FALSE, _("How the checkers move"), NULL);
    gtk_widget_set_halign(pwQsAnim, GTK_ALIGN_START);
    gtk_widget_set_margin_start(pwQsAnim, 14 + 34);     /* under the label */
    gtk_widget_set_tooltip_text(pwQsAnim, _("How the checkers move"));
    box_append_compat(GTK_BOX(menu), pwQsAnim, FALSE, FALSE, 0);
    GTKQuickSettingsSync();

    /* the holder: the menu and, to its right, the handle that closes and opens it */
    {
        GtkWidget *holder = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget *strip = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

        pwLeftHandle = gtk_button_new_with_label("\xE2\x80\xB9");
        gtk_button_set_relief(GTK_BUTTON(pwLeftHandle), GTK_RELIEF_NONE);
        gtk_widget_set_can_focus(pwLeftHandle, FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(pwLeftHandle), "gnubg-lefthandle");
        gtk_widget_set_valign(pwLeftHandle, GTK_ALIGN_CENTER);
        g_signal_connect(pwLeftHandle, "clicked", G_CALLBACK(LeftHandleClicked), NULL);
        gtk_style_context_add_class(gtk_widget_get_style_context(strip), "gnubg-leftstrip");
        gtk_widget_set_size_request(strip, 24, -1);
        gtk_box_pack_start(GTK_BOX(strip), pwLeftHandle, TRUE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(holder), menu, FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(holder), strip, FALSE, FALSE, 0);
        gtk_widget_show_all(holder);
        gtk_widget_set_no_show_all(menu, TRUE);         /* shown and hidden by LeftMenuApply */
        gtk_widget_set_no_show_all(holder, TRUE);       /* hidden in the analysis layout */
        pwLeftHolder = holder;
        LeftMenuApply();
        return holder;
    }
}

/* the buttons of the top bar in the analysis layout call this (the left menu is hidden then) */
extern void
GTKNavigate(int which)
{
    if (which == 0)
        LeftMenuToStartClicked(NULL, NULL);
    else {
        GtkAction *action = pagMainActions ?
            gtk_action_group_get_action(pagMainActions, which == 1 ? "MatchOrSessionStatsAction" :
                                        "SettingsOptionsAction") : NULL;

        if (action)
            gtk_action_activate(action);
    }
}

/* Analysis layout (match over, or a file opened): the left menu with its quick settings goes away (the board gets
 * its width), the toolbar loses Undo, Hint, Resign and Save and gets Home, Game Review and Settings instead, and the
 * right panel opens.  Back to the play layout when a new match starts. */
extern void
GTKSetReviewMode(int f)
{
    GTKShowRematch(FALSE);      /* (GTKMatchOver shows it again right after a match end) */
    fReviewUnsaved = FALSE;     /* (GTKMatchOver sets it again right after a match end) */
    if ((f != 0) == (fReviewMode != 0))
        return;                 /* nothing changes (also keeps the panel as the player left it in a running match) */
    fReviewMode = f;
    if (pwLeftHolder)
        gtk_widget_set_visible(pwLeftHolder, !f);
    if (pwToolbar)
        ToolbarSetReviewMode(pwToolbar, f);
    GTKSetPanelPaneOpen(f);
    if (pwBoard)
        gtk_widget_queue_resize(pwBoard);
    if (pwMain)
        gtk_widget_queue_draw(pwMain);
    ShowBoard();                /* Roll / Double / Take / Pass on the board follow the layout */
}
#endif

#if GTK_CHECK_VERSION(3,0,0)
/* ---- Start screen (UI step: start screen) ----
 * The main window holds a GtkStack: page "game" is the window with board and panels, page "start" is
 * the start screen. The program opens with the start screen; starting or loading a match shows "game",
 * the "Home" button of the left menu comes back to "start". */
static GtkWidget *pwStack = NULL;
static GtkActionGroup *pagMainActions = NULL;

extern void
GTKShowGamePage(void)
{
    if (pwStack)
        gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "game");
}

extern void
GTKShowStartPage(void)
{
    ToolbarEditStop(TRUE);      /* leaving the board (Home): the position editor (if open) is left cleanly */
    if (pwStack)
        gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "start");
}

/* ---- for the Advanced page of the new Settings dialog ---- */
extern void
GTKPlayersDialog(void)
{
    SetPlayers(NULL, 0, NULL);
}

/* a panel window (Commentary, Theory, Command ...): toggled through its menu action */
extern int
GTKPanelActive(const char *szAction)
{
    GtkAction *a = pagMainActions ? gtk_action_group_get_action(pagMainActions, szAction) : NULL;

    return a && GTK_IS_TOGGLE_ACTION(a) && gtk_toggle_action_get_active(GTK_TOGGLE_ACTION(a));
}

/* run one of the main actions (the ones of the old menu bar) by its name, e.g. "CopyPositionIDAction" */
extern void
GTKRunMainAction(const char *szAction)
{
    GtkAction *a = pagMainActions ? gtk_action_group_get_action(pagMainActions, szAction) : NULL;

    if (a)
        gtk_action_activate(a);
}

extern void
GTKPanelToggle(const char *szAction)
{
    GtkAction *a = pagMainActions ? gtk_action_group_get_action(pagMainActions, szAction) : NULL;

    if (a)
        gtk_action_activate(a);
}

static gint
ShortcutLabelCompare(gconstpointer a, gconstpointer b)
{
    const char *la = gtk_action_get_label((GtkAction *) a), *lb = gtk_action_get_label((GtkAction *) b);

    return g_utf8_collate(la ? la : "", lb ? lb : "");
}

static gboolean
ShortcutsKeyPress(GtkWidget * win, GdkEventKey * ev, gpointer UNUSED(p))
{
    if (ev->keyval == GDK_KEY_Escape) {
        gtk_widget_destroy(win);
        return TRUE;
    }
    return FALSE;
}

/* the keys that work: every menu action that has an accelerator (view only) */
extern void
GTKShortcutsDialog(void)
{
    GtkWidget *win, *scroll, *grid;
    GList *acts, *l;
    int row = 0;

    if (!pagMainActions)
        return;
    win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), _("Keyboard shortcuts"));
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(pwMain));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER_ON_PARENT);
    gtk_window_set_default_size(GTK_WINDOW(win), 460, 520);
    grid = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(grid), 40);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_widget_set_margin_start(grid, 24);
    gtk_widget_set_margin_end(grid, 24);
    gtk_widget_set_margin_top(grid, 18);
    gtk_widget_set_margin_bottom(grid, 18);
    acts = g_list_sort(gtk_action_group_list_actions(pagMainActions), ShortcutLabelCompare);
    g_signal_connect(win, "key-press-event", G_CALLBACK(ShortcutsKeyPress), NULL);
    for (l = acts; l; l = l->next) {
        GtkAction *a = l->data;
        const char *path = gtk_action_get_accel_path(a);
        GtkAccelKey key;
        char *label, *name, *p, *q;
        GtkWidget *w;

        if (!path || !gtk_accel_map_lookup_entry(path, &key) || !key.accel_key)
            continue;
        label = g_strdup(gtk_action_get_label(a) ? gtk_action_get_label(a) : gtk_action_get_name(a));
        for (p = q = label; *p; p++)
            if (*p != '_')
                *q++ = *p;
        *q = 0;
        name = gtk_accelerator_get_label(key.accel_key, key.accel_mods);
        w = gtk_label_new(label);
        gtk_widget_set_halign(w, GTK_ALIGN_START);
        gtk_grid_attach(GTK_GRID(grid), w, 0, row, 1, 1);
        w = gtk_label_new(name);
        gtk_widget_set_halign(w, GTK_ALIGN_END);
        gtk_style_context_add_class(gtk_widget_get_style_context(w), "gnubg-set-value");
        gtk_grid_attach(GTK_GRID(grid), w, 1, row, 1, 1);
        row++;
        g_free(label);
        g_free(name);
    }
    g_list_free(acts);
    scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_container_add(GTK_CONTAINER(scroll), grid);
    gtk_container_add(GTK_CONTAINER(win), scroll);
    gtk_widget_show_all(win);
}

/* shows the start screen once the program has finished starting (the first idle round), unless a match
 * was loaded from the command line */
static gboolean
ShowStartPageIdle(gpointer UNUSED(p))
{
    if (!plGame)
        GTKShowStartPage();
    return FALSE;
}

extern void
GTKScheduleStartPage(void)
{
    g_idle_add_full(G_PRIORITY_HIGH, ShowStartPageIdle, NULL, NULL);
}

static void
PlayPageRefresh(void);

static void
StartPlayClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    PlayPageRefresh();
    gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "play");
}

static void
StartAnalyzeClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKOpen(NULL, 0, NULL);
}

static void
StartLockedClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(pwMain), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
                                            "%s", _("Career and Training are coming soon."));

    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

static void
StartSettingsClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GtkAction *action = pagMainActions ? gtk_action_group_get_action(pagMainActions, "SettingsOptionsAction") : NULL;

    if (action)
        gtk_action_activate(action);
}

/* Shark Help: static HTML pages, one folder per language (help/<lang>/index.html, <lang> = two letters).
 * The language is the program's language (Settings > Language); with "System default" it is the Windows language.
 * If that language has no help folder, the English one is used. The folder is searched in the data folder the
 * program uses for its other files, then relative to the program (so a moved install folder still works). */
static char *
HelpLanguageCode(void)
{
    const char *src = NULL;

    /* the Windows language (not the program's language setting, which is hidden) */
#ifdef WIN32
    src = g_win32_getlocale();
#else
    {
        const char *const *names = g_get_language_names();
        src = names ? names[0] : NULL;
    }
#endif
    if (src && g_ascii_isalpha(src[0]) && g_ascii_isalpha(src[1])) {
        char two[3] = { g_ascii_tolower(src[0]), g_ascii_tolower(src[1]), 0 };
        return g_strdup(two);
    }
    return g_strdup("en");
}

static char *
HelpFindIndex(const char *lang)
{
    char *dirs[4];
    char *found = NULL;
    int i;

    dirs[0] = g_build_filename(getPkgDataDir(), "help", NULL);
#ifdef WIN32
    {
        gchar *prefix = g_win32_get_package_installation_directory_of_module(NULL);
        dirs[1] = prefix ? g_build_filename(prefix, "share", "gnubg", "help", NULL) : NULL;
        dirs[2] = prefix ? g_build_filename(prefix, "help", NULL) : NULL;
        g_free(prefix);
    }
#else
    dirs[1] = dirs[2] = NULL;
#endif
    dirs[3] = NULL;
    for (i = 0; i < 3 && !found; i++) {
        char *f;
        if (!dirs[i])
            continue;
        f = g_build_filename(dirs[i], lang, "index.html", NULL);
        if (g_file_test(f, G_FILE_TEST_IS_REGULAR))
            found = f;
        else
            g_free(f);
    }
    for (i = 0; i < 3; i++)
        g_free(dirs[i]);
    return found;
}

extern void
GTKOpenSharkHelp(const char *page)
{
    char *lang = HelpLanguageCode();
    char *file = HelpFindIndex(lang);
    char *uri;

    if (!file && strcmp(lang, "en") != 0)
        file = HelpFindIndex("en");
    g_free(lang);
    if (!file) {
        outputerrf(_("The Help files were not found (folder help in the program's data folder)."));
        return;
    }
    if (page && *page) {            /* "05-analysis.html#levels": a page of the same folder, optional anchor */
        char *dir = g_path_get_dirname(file);
        char *pagepath, *anchor = strchr(page, '#');
        char *pagename = anchor ? g_strndup(page, anchor - page) : g_strdup(page);

        pagepath = g_build_filename(dir, pagename, NULL);
        g_free(file);
        file = pagepath;
        g_free(dir);
        g_free(pagename);
        uri = g_filename_to_uri(file, NULL, NULL);
        if (uri && anchor) {
            char *u2 = g_strconcat(uri, anchor, NULL);
            g_free(uri);
            uri = u2;
        }
    } else
        uri = g_filename_to_uri(file, NULL, NULL);
    if (uri && page && strchr(page, '#') && OpenURLWithAnchor(uri))
        ;                           /* opened at the section */
    else if (uri)
        OpenURL(uri);
    else
        OpenURL(file);
    g_free(uri);
    g_free(file);
}

static void
StartHelpClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKOpenSharkHelp(NULL);
}

static void
StartAboutClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    UserCommand("show version");
}

static void
StartQuitClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKRunMainAction("FileExitAction");
}

/* one of the big buttons: title, small subtitle, and for locked ones a "PRO" tag in the corner */
static GtkWidget *
StartBigButton(const char *title, const char *subtitle, gboolean fLocked, GCallback callback)
{
    GtkWidget *btn = gtk_button_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    GtkWidget *label;
    GtkStyleContext *sc = gtk_widget_get_style_context(btn);

    gtk_widget_set_size_request(top, -1, 20);
    if (fLocked) {
        label = gtk_label_new("PRO");
        gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-pro-tag");
        gtk_box_pack_end(GTK_BOX(top), label, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(box), top, FALSE, FALSE, 0);

    label = gtk_label_new(title);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-big-title");
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
    label = gtk_label_new(subtitle);
    gtk_label_set_justify(GTK_LABEL(label), GTK_JUSTIFY_CENTER);      /* a subtitle may have two lines */
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-big-sub");
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);

    gtk_container_add(GTK_CONTAINER(btn), box);
    /* the four cards have the same size (the widest text no longer widens its card) and are tall enough for a two-line
     * subtitle; they grow upward because the row is anchored at the bottom */
    gtk_widget_set_size_request(btn, 184, 128);
    gtk_style_context_add_class(sc, "gnubg-bigbutton");
    if (fLocked)
        gtk_style_context_add_class(sc, "gnubg-locked");
    g_signal_connect(btn, "clicked", callback, NULL);
    return btn;
}

static GtkWidget *
StartSmallButton(const char *text, GCallback callback)
{
    GtkWidget *btn = gtk_button_new_with_label(text);

    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-startsmall");
    g_signal_connect(btn, "clicked", callback, NULL);
    return btn;
}

static GdkPixbuf *pbStartBackground = NULL;

/* paints the picture so that it covers the whole page (the edges are cut when the proportions differ) */
static gboolean
StartBackgroundDraw(GtkWidget * widget, cairo_t * cr, gpointer UNUSED(p))
{
    int w = gtk_widget_get_allocated_width(widget), h = gtk_widget_get_allocated_height(widget);

    cairo_set_source_rgb(cr, 0.016, 0.173, 0.325);      /* Deep #042C53 behind the picture */
    cairo_paint(cr);
    if (pbStartBackground) {
        double pw = gdk_pixbuf_get_width(pbStartBackground), ph = gdk_pixbuf_get_height(pbStartBackground);
        double s = MAX(w / pw, h / ph);

        cairo_translate(cr, (w - pw * s) / 2, (h - ph * s) / 2);
        cairo_scale(cr, s, s);
        gdk_cairo_set_source_pixbuf(cr, pbStartBackground, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
        cairo_paint(cr);
    }
    return TRUE;
}

/* ---- Play screen: "vs Computer" card (0-4 ply) and the options strip ----
 * (the "vs Bots" and "Custom" cards follow in later steps) */
static const int anPlayLengths[] = { 1, 3, 5, 7, 9, 11, 13, 15, 17, 21, 23, 25, 0 };    /* 0 = unlimited */
int nPlayLevel = 2;            /* ply level of the "vs Computer" card (set gui playlevel) */
int fAnalyzeAfterMatch = FALSE; /* (set gui playanalyze) */

static gboolean
AnalyzeAfterMatchIdle(gpointer UNUSED(p))
{
    GTKAnalyzeCurrent();        /* analyses the match, then shows the match statistics (and the marks) */
    return FALSE;
}

/* called when a match is over and "Analyze after match" is on; runs after the game loop has finished */
extern void
GTKScheduleAnalyzeAfterMatch(void)
{
    g_idle_add(AnalyzeAfterMatchIdle, NULL);
}
static GtkWidget *pwPlayLength, *pwPlayDice, *pwPlayCube, *pwPlayAnalyze, *pwPlayAnalyzeText;

/* the Dice choice of the Play screen: Normal, Shark Bite or Re-roll */
static const char *
PlayDiceName(void)
{
    int n = gtk_combo_box_get_active(GTK_COMBO_BOX(pwPlayDice));

    return n == 1 ? _("Shark Bite") : n == 2 ? _("Re-roll") : _("Normal");
}
static GtkWidget *pwPlayJacobyRow, *pwPlayJacoby;
static GtkWidget *apwPlayLevel[5];

/* The commands that started the last match from the Play, Bots or Custom screen are kept: "Rematch" runs them
 * again (same players, same length, cube and dice). */
static GPtrArray *pStartCmds = NULL;
static int fStartRecord = FALSE;        /* TRUE while such a match is being started */
static int fStartReplay = FALSE;        /* TRUE while the commands are being run again (Rematch) */

static void
StartRecordBegin(void)
{
    if (pStartCmds)
        g_ptr_array_free(pStartCmds, TRUE);
    pStartCmds = g_ptr_array_new_with_free_func(g_free);
    fStartRecord = TRUE;
}

static void
PlayCmd(const char *fmt, ...)
{
    va_list args;
    gchar *cmd;

    va_start(args, fmt);
    cmd = g_strdup_vprintf(fmt, args);
    va_end(args);
    if (fStartRecord && !fStartReplay && pStartCmds)
        g_ptr_array_add(pStartCmds, g_strdup(cmd));
    UserCommand(cmd);
    g_free(cmd);
}

/* a new match is starting: not from our screens (a menu command, a file...) = the old start no longer fits */
extern void
GTKMatchStarting(void)
{
    if (!fStartRecord && pStartCmds) {
        g_ptr_array_free(pStartCmds, TRUE);
        pStartCmds = NULL;
    }
    GTKShowRematch(FALSE);
}

/* the Rematch button of the match card: the same match again */
extern void
GTKRematch(void)
{
    guint i;

    if (!pStartCmds || !pStartCmds->len)
        return;
    fStopRequest = FALSE;       /* no Stop flag of the match before */
    MT_SafeSet(&fInterrupt, FALSE);
    fStartRecord = fStartReplay = TRUE;
    outputoff();
    for (i = 0; i < pStartCmds->len; i++)
        UserCommand(g_ptr_array_index(pStartCmds, i));
    outputon();
    fStartRecord = fStartReplay = FALSE;
    ShowBoard();
}

/* the match is over: offer the rematch if it came from our screens */
extern void
GTKMatchOver(void)
{
    fReviewUnsaved = TRUE;      /* the finished match exists only in memory until it is saved */
    GTKShowRematch(pStartCmds && pStartCmds->len > 0);
}

/* the match was saved (as a SHARK file): leaving its analysis view needs no question any more */
extern void
GTKMatchSaved(void)
{
    fReviewUnsaved = FALSE;
}

static void
PlayLevelToggled(GtkToggleButton * btn, gpointer UNUSED(p))
{
    if (gtk_toggle_button_get_active(btn))
        nPlayLevel = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ply"));
}

static void
PlayLengthChanged(GtkComboBox * combo, gpointer UNUSED(p))
{
    int i = gtk_combo_box_get_active(combo);

    /* Jacoby only matters (and is only shown) when the match length is unlimited */
    gtk_widget_set_visible(pwPlayJacobyRow, i >= 0 && anPlayLengths[i] == 0);
}

static void
PlayAnalyzeToggled(GtkSwitch * sw, gboolean state, gpointer UNUSED(p))
{
    fAnalyzeAfterMatch = state;
    gtk_label_set_text(GTK_LABEL(pwPlayAnalyzeText),
                       state ? _("After the match, the analysis level saved in the analysis settings is used automatically.")
                       : _("No automatic analysis. You can still analyze the match afterwards with any level you want."));
    gtk_switch_set_state(sw, state);
}

static void
PlayBackClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GTKShowStartPage();
}

/* Starts a match with the options of the Play screen. Player 0 is the computer (at the chosen ply level) or,
 * when szBotFile is given, that bot personality (szBotName is its name); player 1 is the human. */
/* The part every way of starting has in common: the options of the Play screen, the two names for this
 * match (a new match takes them from the default names, which are put back afterwards) and the new match.
 * The players must already be set up. */
static void
PlayRunMatch(const char *szName0, const char *szName1)
{
    int iLen = gtk_combo_box_get_active(GTK_COMBO_BOX(pwPlayLength));
    int nLen = iLen >= 0 ? anPlayLengths[iLen] : 7;
    char szOrig0[MAX_NAME_LEN], szOrig1[MAX_NAME_LEN];

    GTKClearStatus();           /* no left-over message of the match before */
    PlayCmd("set matchlength %d", nLen);        /* the length is remembered for the next time */
    PlayCmd("set cube use %s", gtk_switch_get_active(GTK_SWITCH(pwPlayCube)) ? "on" : "off");
    {
        int nDice = gtk_combo_box_get_active(GTK_COMBO_BOX(pwPlayDice));

        /* Shark Bite and Re-roll exclude each other: switching one on switches the other off */
        if (nDice == 2)
            PlayCmd("set reroll on");
        else {
            PlayCmd("set reroll off");
            PlayCmd("set sharkbite %s", nDice == 1 ? "on" : "off");
        }
    }
    if (nLen == 0)
        PlayCmd("set jacoby %s", gtk_switch_get_active(GTK_SWITCH(pwPlayJacoby)) ? "on" : "off");

    strcpy(szOrig0, default_names[0]);
    strcpy(szOrig1, default_names[1]);
    PlayCmd("set defaultnames \"%s\" \"%s\"", szName0, szName1);

    if (nLen == 0)
        PlayCmd("new session");
    else
        PlayCmd("new match %d", nLen);

    PlayCmd("set defaultnames \"%s\" \"%s\"", szOrig0, szOrig1);

    /* the player cards show the names of the players of this match (not the default names that were just put back) */
    /* (this command takes the rest of the line as the name: no quotes) */
    PlayCmd("set player 0 name %s", szName0);
    PlayCmd("set player 1 name %s", szName1);

    /* remember the options of the Play screen (level, length, dice, cube, Jacoby, analyse after match) */
    UserCommand("save settings");
    fStartRecord = FALSE;       /* the match is started: recording done */
}

static void
PlayLaunch(const char *szBotFile, const char *szBotName)
{
    gchar *name;

    fStopRequest = FALSE;       /* a stopped or finished match must not leave its Stop flags behind */
    MT_SafeSet(&fInterrupt, FALSE);
    outputoff();                /* no "now plays with personality ..." messages while the match is set up */
    StartRecordBegin();

    PlayCmd("set player 0 gnubg");
    if (szBotFile) {
        PlayCmd("set player 0 personality %s", szBotFile);
    } else {
        if (ap[0].pPersona)
            PlayCmd("set player 0 personality none");
        PlayCmd("set player 0 chequer evaluation plies %d", nPlayLevel);
        PlayCmd("set player 0 cube evaluation plies %d", nPlayLevel);
    }
    PlayCmd("set player 1 human");

    name = szBotFile ? g_strdup(szBotName) : g_strdup_printf("Computer %d-ply", nPlayLevel);
    PlayRunMatch(name, default_names[1]);
    g_free(name);
    outputon();
    ShowBoard();                /* (ShowBoard does nothing while the output is off) cards show the new names */
}

/* The options of the Play screen come from the saved settings (they are loaded after the window was built):
 * put them into the widgets every time the Play screen is entered from the start screen. */
static void
PlayPageRefresh(void)
{
    int i;

    if (!pwPlayLength || !pwPlayDice || !pwPlayCube || !pwPlayAnalyze || !pwPlayJacoby)
        return;

    if (nPlayLevel >= 0 && nPlayLevel <= 4 && apwPlayLevel[nPlayLevel])
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apwPlayLevel[nPlayLevel]), TRUE);
    for (i = 0; i < (int) G_N_ELEMENTS(anPlayLengths); i++)
        if (anPlayLengths[i] == (int) nDefaultLength) {
            gtk_combo_box_set_active(GTK_COMBO_BOX(pwPlayLength), i);
            break;
        }
    gtk_combo_box_set_active(GTK_COMBO_BOX(pwPlayDice), fSharkBite ? 1 : fReroll ? 2 : 0);
    gtk_switch_set_active(GTK_SWITCH(pwPlayCube), fCubeUse != 0);
    gtk_switch_set_active(GTK_SWITCH(pwPlayJacoby), fJacoby != 0);
    gtk_switch_set_active(GTK_SWITCH(pwPlayAnalyze), fAnalyzeAfterMatch != 0);
}
static void
PlayStartMatchClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    PlayLaunch(NULL, NULL);
}

/* ---- Bots page: the list of personality bots, strongest first ---- */
enum { BOT_COL_NUM, BOT_COL_PIC, BOT_COL_NAME, BOT_COL_DESC, BOT_COL_PR, BOT_COL_FILE, BOT_COL_COUNT };
static GtkWidget *pwBotsTree = NULL, *pwBotsPlayButton = NULL, *pwBotsSummary = NULL;

/* A round picture (size x size) for a player card or a list:
 *   kind 0: a Shark-blue circle with the initial letter (the default picture of a human player)
 *   kind 1: the portrait of a bot: bot_portraits/<first name>.png (the name without its title, lowercase);
 *           without a file a Shark-blue circle with the initial letter
 *   kind 2: the shark fin on a white circle (the computer player without a personality) */
/* the outline of a picture: a circle, or a square with rounded corners */
static void
PictureOutline(cairo_t * cr, int size, gboolean fCircle, double inset)
{
    if (fCircle)
        cairo_arc(cr, size / 2.0, size / 2.0, size / 2.0 - inset, 0, 2 * G_PI);
    else {
        double r = 10.0, a = inset, b = size - inset;

        cairo_new_sub_path(cr);
        cairo_arc(cr, b - r, a + r, r, -G_PI / 2, 0);
        cairo_arc(cr, b - r, b - r, r, 0, G_PI / 2);
        cairo_arc(cr, a + r, b - r, r, G_PI / 2, G_PI);
        cairo_arc(cr, a + r, a + r, r, G_PI, 3 * G_PI / 2);
        cairo_close_path(cr);
    }
}

/* the photo a human player chose: <home>/photos/<name>.png (lower case, letters and digits only), or NULL */
extern gchar *
PlayerPhotoPath(const char *szName)
{
    GString *gs = g_string_new(NULL);
    gchar *path;
    const char *p;

    for (p = szName; *p; p++)
        if (g_ascii_isalnum(*p))
            g_string_append_c(gs, g_ascii_tolower(*p));
    if (!gs->len)
        g_string_append(gs, "player");
    g_string_append(gs, ".png");
    path = g_build_filename(szHomeDirectory, "photos", gs->str, NULL);
    g_string_free(gs, TRUE);
    return path;
}

static GdkPixbuf *
PlayerPicture(const char *szNameIn, int kind, int size, gboolean fCircle)
{
    /* the second player with the same bot name is called "SGM Bruce (2)": the portrait is the one of "SGM Bruce" */
    char szStripped[MAX_NAME_LEN + 8];
    const char *szName = szNameIn;
    const char *szFirst;

    if (kind != 0 && szNameIn) {
        size_t n = strlen(szNameIn);

        g_strlcpy(szStripped, szNameIn, sizeof szStripped);
        if (n > 4 && szStripped[n - 1] == ')') {
            char *pOpen = strrchr(szStripped, '(');

            if (pOpen && pOpen > szStripped && pOpen[-1] == ' ' && g_ascii_isdigit(pOpen[1]))
                pOpen[-1] = 0;
        }
        szName = szStripped;
    }
    szFirst = strrchr(szName, ' ');
    gchar *lower = g_ascii_strdown(szFirst ? szFirst + 1 : szName, -1);
    gchar *rel = kind == 2 ? g_strdup("pixmaps/shark_fin.png") : g_strdup_printf("bot_portraits/%s.png", lower);
    gchar *path = BuildFilename(rel);
    gboolean fFile = kind != 0 && g_file_test(path, G_FILE_TEST_EXISTS);
    GdkPixbuf *src = NULL;
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
    cairo_t *cr = cairo_create(surf);
    GdkPixbuf *result;

    if (kind == 0) {            /* a human player: the photo he chose, if any */
        gchar *photo = PlayerPhotoPath(szName);

        if (g_file_test(photo, G_FILE_TEST_EXISTS)) {
            src = gdk_pixbuf_new_from_file_at_scale(photo, size, size, FALSE, NULL);
            fFile = FALSE;
        }
        g_free(photo);
    } else if (fFile)
        src = kind == 2 ? gdk_pixbuf_new_from_file_at_scale(path, (int) (size * 0.78), -1, TRUE, NULL) :
            gdk_pixbuf_new_from_file_at_scale(path, size, size, FALSE, NULL);

    cairo_save(cr);
    PictureOutline(cr, size, fCircle, 0);
    cairo_clip(cr);
    if (kind == 2) {
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_paint(cr);
        if (src) {
            gdk_cairo_set_source_pixbuf(cr, src, (size - gdk_pixbuf_get_width(src)) / 2.0,
                                        (size - gdk_pixbuf_get_height(src)) / 2.0);
            cairo_paint(cr);
        }
    } else if (src) {
        gdk_cairo_set_source_pixbuf(cr, src, 0, 0);
        cairo_paint(cr);
    } else {
        gchar init[2] = { g_ascii_toupper(kind == 1 && szFirst ? szFirst[1] : szName[0]), 0 };
        cairo_text_extents_t te;

        cairo_set_source_rgb(cr, 0.094, 0.373, 0.647);  /* Shark blue #185FA5 */
        cairo_paint(cr);
        cairo_set_source_rgb(cr, 1, 1, 1);
        cairo_select_font_face(cr, "Segoe UI", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, size * 0.5);
        cairo_text_extents(cr, init, &te);
        cairo_move_to(cr, (size - te.width) / 2 - te.x_bearing, (size - te.height) / 2 - te.y_bearing);
        cairo_show_text(cr, init);
    }
    if (src)
        g_object_unref(src);
    cairo_restore(cr);
    if (kind == 2) {            /* thin border for the white picture */
        PictureOutline(cr, size, fCircle, 0.5);
        cairo_set_source_rgb(cr, 0.71, 0.83, 0.96);     /* #B5D4F4 */
        cairo_set_line_width(cr, 1.0);
        cairo_stroke(cr);
    }
    cairo_destroy(cr);
    cairo_surface_flush(surf);
    result = gdk_pixbuf_get_from_surface(surf, 0, 0, size, size);
    cairo_surface_destroy(surf);
    g_free(lower);
    g_free(rel);
    g_free(path);
    return result;
}

extern GdkPixbuf *
PlayerRoundPicture(const char *szName, int kind, int size)
{
    return PlayerPicture(szName, kind, size, TRUE);
}

/* the same as a square with rounded corners: the big picture of a player card */
extern GdkPixbuf *
PlayerSquarePicture(const char *szName, int kind, int size)
{
    return PlayerPicture(szName, kind, size, FALSE);
}

/* the portrait of a bot, for the Bots page */
static GdkPixbuf *
BotRoundPicture(const char *szName, int size)
{
    return PlayerRoundPicture(szName, 1, size);
}
static void
BotsShowPage(void)
{
    /* the options of the Play screen apply to the match: show them */
    int iLen = gtk_combo_box_get_active(GTK_COMBO_BOX(pwPlayLength));
    gchar *len = (iLen >= 0 && anPlayLengths[iLen]) ? g_strdup_printf(ngettext("%d point", "%d points", anPlayLengths[iLen]),
                                                                       anPlayLengths[iLen]) : g_strdup(_("Unlimited"));
    gchar *sz = g_strdup_printf(_("Match: %s  -  Cube: %s  -  Dice: %s   (change these on the Play screen)"), len,
                                gtk_switch_get_active(GTK_SWITCH(pwPlayCube)) ? _("on") : _("off"),
                                PlayDiceName());

    gtk_label_set_text(GTK_LABEL(pwBotsSummary), sz);
    g_free(sz);
    g_free(len);
    gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "bots");
}

static void
BotsBackClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "play");
}

static void
BotsSelectionChanged(GtkTreeSelection * sel, gpointer UNUSED(p))
{
    gtk_widget_set_sensitive(pwBotsPlayButton, gtk_tree_selection_get_selected(sel, NULL, NULL));
}

static void
BotsPlayClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    GtkTreeModel *model;
    GtkTreeIter iter;
    gchar *file, *name;

    if (!gtk_tree_selection_get_selected(gtk_tree_view_get_selection(GTK_TREE_VIEW(pwBotsTree)), &model, &iter))
        return;
    gtk_tree_model_get(model, &iter, BOT_COL_FILE, &file, BOT_COL_NAME, &name, -1);
    PlayLaunch(file, name);
    g_free(file);
    g_free(name);
}

static GtkWidget *
CreateBotsPage(void)
{
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *card = gtk_frame_new(NULL);
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    GtkWidget *bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *btn, *label;
    GtkListStore *store = gtk_list_store_new(BOT_COL_COUNT, G_TYPE_INT, GDK_TYPE_PIXBUF, G_TYPE_STRING, G_TYPE_STRING,
                                             G_TYPE_STRING, G_TYPE_STRING);
    GtkCellRenderer *r;
    GtkTreeViewColumn *col;
    GList *list = BotPersonaList(), *l;
    int n = 0;

    gtk_style_context_add_class(gtk_widget_get_style_context(outer), "gnubg-flatpage");
    gtk_container_set_border_width(GTK_CONTAINER(outer), 40);

    btn = gtk_button_new_with_label(_("Back"));
    g_signal_connect(btn, "clicked", G_CALLBACK(BotsBackClicked), NULL);
    gtk_box_pack_start(GTK_BOX(head), btn, FALSE, FALSE, 0);
    label = gtk_label_new(_("Play against a bot"));
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-page-title");
    gtk_box_pack_start(GTK_BOX(head), label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), head, FALSE, FALSE, 0);

    /* rows: strongest at the top; a row is only SELECTED by a click (no double click start) */
    for (l = list; l; l = l->next) {
        botlistentry *pe = l->data;
        gchar *pr;
        GdkPixbuf *pic;
        double rShown = pe->rSortPr;

        if (pe->szError)
            continue;
        /* Aaron is shown as 5.0 (the user's wish) although his measured median PR is 5.05 */
        if (!strcmp(pe->szFile, "ag2"))
            pr = g_strdup("5.0");
        else
            pr = rShown >= 0 ? g_strdup_printf("%.1f", rShown) : g_strdup("-");
        pic = BotRoundPicture(pe->szName, 36);
        gtk_list_store_insert_with_values(store, NULL, -1, BOT_COL_NUM, ++n, BOT_COL_PIC, pic, BOT_COL_NAME, pe->szName,
                                          BOT_COL_DESC, pe->szDescription, BOT_COL_PR, pr, BOT_COL_FILE, pe->szFile, -1);
        g_object_unref(pic);
        g_free(pr);
    }
    BotPersonaListFree(list);

    pwBotsTree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(store);
    gtk_tree_view_set_grid_lines(GTK_TREE_VIEW(pwBotsTree), GTK_TREE_VIEW_GRID_LINES_HORIZONTAL);
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(pwBotsTree)), GTK_SELECTION_SINGLE);

    r = gtk_cell_renderer_text_new();
    g_object_set(r, "xalign", 1.0, "yalign", 0.5, "ypad", 4, "xpad", 10, NULL);
    col = gtk_tree_view_column_new_with_attributes("#", r, "text", BOT_COL_NUM, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(pwBotsTree), col);

    /* picture + name in one column */
    col = gtk_tree_view_column_new();
    gtk_tree_view_column_set_title(col, _("Name"));
    r = gtk_cell_renderer_pixbuf_new();
    g_object_set(r, "ypad", 3, "xpad", 8, NULL);
    gtk_tree_view_column_pack_start(col, r, FALSE);
    gtk_tree_view_column_add_attribute(col, r, "pixbuf", BOT_COL_PIC);
    r = gtk_cell_renderer_text_new();
    g_object_set(r, "ypad", 3, "xpad", 6, "weight", 600, NULL);
    gtk_tree_view_column_pack_start(col, r, TRUE);
    gtk_tree_view_column_add_attribute(col, r, "text", BOT_COL_NAME);
    gtk_tree_view_append_column(GTK_TREE_VIEW(pwBotsTree), col);

    r = gtk_cell_renderer_text_new();
    g_object_set(r, "yalign", 0.5, "ypad", 4, "xpad", 10, "wrap-mode", PANGO_WRAP_WORD, "wrap-width", 1000, NULL);
    col = gtk_tree_view_column_new_with_attributes(_("Style and Playing Level"), r, "text", BOT_COL_DESC, NULL);
    gtk_tree_view_column_set_expand(col, TRUE);
    gtk_tree_view_append_column(GTK_TREE_VIEW(pwBotsTree), col);

    r = gtk_cell_renderer_text_new();
    g_object_set(r, "xalign", 1.0, "yalign", 0.5, "ypad", 4, "xpad", 10, NULL);
    col = gtk_tree_view_column_new_with_attributes(_("Median PR"), r, "text", BOT_COL_PR, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(pwBotsTree), col);

    gtk_container_add(GTK_CONTAINER(sw), pwBotsTree);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(card), sw);
    gtk_style_context_add_class(gtk_widget_get_style_context(card), "gnubg-playcard");
    gtk_box_pack_start(GTK_BOX(outer), card, TRUE, TRUE, 0);

    pwBotsSummary = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(pwBotsSummary), "gnubg-playcard-text");
    gtk_box_pack_start(GTK_BOX(bottom), pwBotsSummary, FALSE, FALSE, 0);
    pwBotsPlayButton = gtk_button_new_with_label(_("Play against selected bot"));
    gtk_style_context_add_class(gtk_widget_get_style_context(pwBotsPlayButton), "suggested-action");
    gtk_widget_set_sensitive(pwBotsPlayButton, FALSE);
    gtk_widget_set_halign(pwBotsPlayButton, GTK_ALIGN_END);
    g_signal_connect(pwBotsPlayButton, "clicked", G_CALLBACK(BotsPlayClicked), NULL);
    gtk_box_pack_end(GTK_BOX(bottom), pwBotsPlayButton, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), bottom, FALSE, FALSE, 0);

    g_signal_connect(gtk_tree_view_get_selection(GTK_TREE_VIEW(pwBotsTree)), "changed",
                     G_CALLBACK(BotsSelectionChanged), NULL);
    return outer;
}

static GtkWidget *PlayCard(const char *title, const char *text, gboolean fSelected, GtkWidget ** ppwBody);
static GtkWidget *PlayOption(const char *label, GtkWidget * control);

/* ---- Custom page: choose each side freely (human, computer or bot) ---- */
enum { SIDE_HUMAN, SIDE_COMPUTER, SIDE_BOT };
static struct {
    int type;
    int ply;
    GtkWidget *stack, *entry, *combo;
} customSide[2] = { { SIDE_COMPUTER, 2, NULL, NULL, NULL }, { SIDE_HUMAN, 2, NULL, NULL, NULL } };
static GtkWidget *pwCustomSummary = NULL;

static void
CustomTypeToggled(GtkToggleButton * btn, gpointer UNUSED(p))
{
    int side = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "side"));
    int type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "type"));
    static const char *const names[] = { "human", "computer", "bot" };

    if (!gtk_toggle_button_get_active(btn))
        return;
    customSide[side].type = type;
    gtk_stack_set_visible_child_name(GTK_STACK(customSide[side].stack), names[type]);
}

static void
CustomPlyToggled(GtkToggleButton * btn, gpointer UNUSED(p))
{
    if (gtk_toggle_button_get_active(btn))
        customSide[GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "side"))].ply =
            GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "ply"));
}

static void
CustomBackClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "play");
}

static void
CustomStartClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    gchar *aszName[2] = { NULL, NULL };
    int i;
    /* one human against a computer or bot: the human always sits at the bottom (player 1), where the board is drawn from
     * his side; chosen as White (top), he and his opponent change places (the colours follow the seats) */
    const int fSwap = customSide[0].type == SIDE_HUMAN && customSide[1].type != SIDE_HUMAN;

    /* a stopped or finished match must not leave its Stop flags behind: they make "new match" refuse silently */
    fStopRequest = FALSE;
    MT_SafeSet(&fInterrupt, FALSE);
    outputoff();
    StartRecordBegin();
    for (i = 0; i < 2; i++) {
        const int s = fSwap ? 1 - i : i;       /* the side of the page that sits in seat i */

        switch (customSide[s].type) {
        case SIDE_HUMAN:
            PlayCmd("set player %d human", i);
            {
                const char *sz = gtk_entry_get_text(GTK_ENTRY(customSide[s].entry));

                aszName[i] = g_strdup(sz && *sz ? sz : default_names[i]);
            }
            break;
        case SIDE_COMPUTER:
            PlayCmd("set player %d gnubg", i);
            if (ap[i].pPersona)
                PlayCmd("set player %d personality none", i);
            PlayCmd("set player %d chequer evaluation plies %d", i, customSide[s].ply);
            PlayCmd("set player %d cube evaluation plies %d", i, customSide[s].ply);
            aszName[i] = g_strdup_printf("Computer %d-ply", customSide[s].ply);
            break;
        default:
            {
                const char *file = gtk_combo_box_get_active_id(GTK_COMBO_BOX(customSide[s].combo));
                gchar *text = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(customSide[s].combo));

                PlayCmd("set player %d gnubg", i);
                if (file)
                    PlayCmd("set player %d personality %s", i, file);
                aszName[i] = text ? text : g_strdup(default_names[i]);
            }
            break;
        }
    }
    /* two computers or bots with the same name would confuse the match: make the second one different */
    if (!strcmp(aszName[0], aszName[1])) {
        gchar *sz = g_strdup_printf("%s (2)", aszName[1]);

        g_free(aszName[1]);
        aszName[1] = sz;
    }
    PlayRunMatch(aszName[0], aszName[1]);
    g_free(aszName[0]);
    g_free(aszName[1]);
    outputon();
    ShowBoard();                /* (ShowBoard does nothing while the output is off) cards show the new names */
}

static GtkWidget *
CustomSideCard(int side, const char *title)
{
    static const char *const typeNames[] = { N_("Human"), N_("Computer"), N_("Bot") };
    static const char *const stackNames[] = { "human", "computer", "bot" };
    GtkWidget *body, *card = PlayCard(title, "", FALSE, &body);
    GtkWidget *types = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *levels = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *btn;
    GSList *group = NULL, *group2 = NULL;
    GList *list = BotPersonaList(), *l;
    int i;

    for (i = 0; i < 3; i++) {
        btn = gtk_radio_button_new_with_label(group, gettext(typeNames[i]));
        group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(btn));
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(btn), FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-levelpill");
        g_object_set_data(G_OBJECT(btn), "side", GINT_TO_POINTER(side));
        g_object_set_data(G_OBJECT(btn), "type", GINT_TO_POINTER(i));
        if (i == customSide[side].type)
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn), TRUE);
        g_signal_connect(btn, "toggled", G_CALLBACK(CustomTypeToggled), NULL);
        gtk_box_pack_start(GTK_BOX(types), btn, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(body), types, FALSE, FALSE, 8);

    customSide[side].stack = gtk_stack_new();
    /* human: name */
    customSide[side].entry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(customSide[side].entry), default_names[side]);
    gtk_entry_set_max_length(GTK_ENTRY(customSide[side].entry), MAX_NAME_LEN - 1);
    gtk_widget_set_halign(customSide[side].entry, GTK_ALIGN_START);
    gtk_stack_add_named(GTK_STACK(customSide[side].stack), PlayOption(_("Name"), customSide[side].entry), "human");
    /* computer: ply */
    for (i = 0; i <= 4; i++) {
        gchar *text = g_strdup_printf("%d-ply", i);

        btn = gtk_radio_button_new_with_label(group2, text);
        g_free(text);
        group2 = gtk_radio_button_get_group(GTK_RADIO_BUTTON(btn));
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(btn), FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-levelpill");
        g_object_set_data(G_OBJECT(btn), "side", GINT_TO_POINTER(side));
        g_object_set_data(G_OBJECT(btn), "ply", GINT_TO_POINTER(i));
        if (i == customSide[side].ply)
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn), TRUE);
        g_signal_connect(btn, "toggled", G_CALLBACK(CustomPlyToggled), NULL);
        gtk_box_pack_start(GTK_BOX(levels), btn, FALSE, FALSE, 0);
    }
    gtk_stack_add_named(GTK_STACK(customSide[side].stack), PlayOption(_("Level"), levels), "computer");
    /* bot: list, strongest first */
    customSide[side].combo = gtk_combo_box_text_new();
    for (l = list; l; l = l->next) {
        botlistentry *pe = l->data;

        if (!pe->szError)
            gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(customSide[side].combo), pe->szFile, pe->szName);
    }
    BotPersonaListFree(list);
    gtk_combo_box_set_wrap_width(GTK_COMBO_BOX(customSide[side].combo), 1);       /* (a list menu: no blank block above the first bot) */
    gtk_combo_box_set_active(GTK_COMBO_BOX(customSide[side].combo), 0);
    gtk_stack_add_named(GTK_STACK(customSide[side].stack), PlayOption(_("Bot"), customSide[side].combo), "bot");

    gtk_box_pack_start(GTK_BOX(body), customSide[side].stack, FALSE, FALSE, 0);
    gtk_stack_set_visible_child_name(GTK_STACK(customSide[side].stack), stackNames[customSide[side].type]);
    return card;
}

static void
CustomShowPage(void)
{
    int iLen = gtk_combo_box_get_active(GTK_COMBO_BOX(pwPlayLength));
    gchar *len = (iLen >= 0 && anPlayLengths[iLen]) ? g_strdup_printf(ngettext("%d point", "%d points", anPlayLengths[iLen]),
                                                                       anPlayLengths[iLen]) : g_strdup(_("Unlimited"));
    gchar *sz = g_strdup_printf(_("Match: %s  -  Cube: %s  -  Dice: %s   (change these on the Play screen)"), len,
                                gtk_switch_get_active(GTK_SWITCH(pwPlayCube)) ? _("on") : _("off"),
                                PlayDiceName());

    gtk_label_set_text(GTK_LABEL(pwCustomSummary), sz);
    g_free(sz);
    g_free(len);
    gtk_stack_set_visible_child_name(GTK_STACK(pwStack), "custom");
}

static GtkWidget *
CreateCustomPage(void)
{
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *mid = gtk_box_new(GTK_ORIENTATION_VERTICAL, 28);
    GtkWidget *cards = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    GtkWidget *bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *btn, *label;

    gtk_style_context_add_class(gtk_widget_get_style_context(outer), "gnubg-flatpage");
    gtk_container_set_border_width(GTK_CONTAINER(outer), 40);
    gtk_widget_set_valign(mid, GTK_ALIGN_CENTER);

    btn = gtk_button_new_with_label(_("Back"));
    g_signal_connect(btn, "clicked", G_CALLBACK(CustomBackClicked), NULL);
    gtk_box_pack_start(GTK_BOX(head), btn, FALSE, FALSE, 0);
    label = gtk_label_new(_("Custom match"));
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-page-title");
    gtk_box_pack_start(GTK_BOX(head), label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), head, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), mid, TRUE, TRUE, 0);

    gtk_box_pack_start(GTK_BOX(cards), CustomSideCard(0, _("White (top)")), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(cards), CustomSideCard(1, _("Black (bottom)")), TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(mid), cards, FALSE, FALSE, 0);

    pwCustomSummary = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(pwCustomSummary), "gnubg-playcard-text");
    gtk_box_pack_start(GTK_BOX(bottom), pwCustomSummary, FALSE, FALSE, 0);
    btn = gtk_button_new_with_label(_("Start match"));
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "suggested-action");
    g_signal_connect(btn, "clicked", G_CALLBACK(CustomStartClicked), NULL);
    gtk_box_pack_end(GTK_BOX(bottom), btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), bottom, FALSE, FALSE, 0);        /* at the bottom, like on the bots page */
    return outer;
}

static void
PlayChooseBotClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    BotsShowPage();
}

static void
PlayCustomClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    CustomShowPage();
}

static GtkWidget *
PlayCard(const char *title, const char *text, gboolean fSelected, GtkWidget ** ppwBody)
{
    GtkWidget *frame = gtk_frame_new(NULL);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *label;

    gtk_container_set_border_width(GTK_CONTAINER(box), 18);
    gtk_container_add(GTK_CONTAINER(frame), box);
    gtk_style_context_add_class(gtk_widget_get_style_context(frame), "gnubg-playcard");
    if (fSelected)
        gtk_style_context_add_class(gtk_widget_get_style_context(frame), "gnubg-playcard-selected");

    label = gtk_label_new(title);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-playcard-title");
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
    label = gtk_label_new(text);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_line_wrap(GTK_LABEL(label), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(label), 36);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-playcard-text");
    gtk_box_pack_start(GTK_BOX(box), label, FALSE, FALSE, 0);
    *ppwBody = box;
    return frame;
}

static GtkWidget *
PlayOption(const char *label, GtkWidget * control)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *l = gtk_label_new(label);

    gtk_widget_set_halign(l, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(l), "gnubg-playcard-text");
    gtk_box_pack_start(GTK_BOX(box), l, FALSE, FALSE, 0);
    gtk_widget_set_halign(control, GTK_ALIGN_START);
    gtk_box_pack_start(GTK_BOX(box), control, FALSE, FALSE, 0);
    return box;
}

static GtkWidget *
CreatePlayPage(void)
{
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    GtkWidget *page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 28);        /* cards and options: centred */
    GtkWidget *head = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    GtkWidget *cards = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    GtkWidget *card, *body, *row, *label, *btn, *levels, *strip, *sbox;
    GSList *group = NULL;
    int i;

    gtk_style_context_add_class(gtk_widget_get_style_context(outer), "gnubg-flatpage");
    gtk_container_set_border_width(GTK_CONTAINER(outer), 40);
    gtk_widget_set_valign(page, GTK_ALIGN_CENTER);

    /* header: Back + title */
    btn = gtk_button_new_with_label(_("Back"));
    g_signal_connect(btn, "clicked", G_CALLBACK(PlayBackClicked), NULL);
    gtk_box_pack_start(GTK_BOX(head), btn, FALSE, FALSE, 0);
    label = gtk_label_new(_("Play"));
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-page-title");
    gtk_box_pack_start(GTK_BOX(head), label, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), head, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(outer), page, TRUE, TRUE, 0);

    /* card 1: vs Computer */
    card = PlayCard(_("vs Computer"), _("Play against the computer. Pick how deep it thinks: more plies is stronger and slower."),
                    TRUE, &body);
    levels = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    for (i = 0; i <= 4; i++) {
        gchar *text = g_strdup_printf("%d-ply", i);

        btn = gtk_radio_button_new_with_label(group, text);
        g_free(text);
        group = gtk_radio_button_get_group(GTK_RADIO_BUTTON(btn));
        gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(btn), FALSE);
        gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-levelpill");
        g_object_set_data(G_OBJECT(btn), "ply", GINT_TO_POINTER(i));
        apwPlayLevel[i] = btn;
        if (i == nPlayLevel)
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn), TRUE);
        g_signal_connect(btn, "toggled", G_CALLBACK(PlayLevelToggled), NULL);
        gtk_box_pack_start(GTK_BOX(levels), btn, FALSE, FALSE, 0);
    }
    gtk_box_pack_start(GTK_BOX(body), levels, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(cards), card, TRUE, TRUE, 0);

    /* card 2 and 3 come in the next steps */
    card = PlayCard(_("vs Bots"), _("16 personality bots. Each has a style description and a median PR."), FALSE, &body);
    btn = gtk_button_new_with_label(_("Choose a bot"));
    gtk_widget_set_halign(btn, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-levelpill");
    g_signal_connect(btn, "clicked", G_CALLBACK(PlayChooseBotClicked), NULL);
    gtk_box_pack_start(GTK_BOX(body), btn, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(cards), card, TRUE, TRUE, 0);

    card = PlayCard(_("Custom"), _("Choose each side freely: human, computer or bot."), FALSE, &body);
    btn = gtk_button_new_with_label(_("Set up players"));
    gtk_widget_set_halign(btn, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "gnubg-levelpill");
    g_signal_connect(btn, "clicked", G_CALLBACK(PlayCustomClicked), NULL);
    gtk_box_pack_start(GTK_BOX(body), btn, FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(cards), card, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(page), cards, FALSE, FALSE, 0);

    /* options strip */
    strip = gtk_frame_new(NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(strip), "gnubg-playcard");
    sbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_container_set_border_width(GTK_CONTAINER(sbox), 18);
    gtk_container_add(GTK_CONTAINER(strip), sbox);

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 36);

    pwPlayLength = gtk_combo_box_text_new();
    for (i = 0; i < (int) G_N_ELEMENTS(anPlayLengths); i++) {
        gchar *text = anPlayLengths[i] ? g_strdup_printf("%d", anPlayLengths[i]) : g_strdup(_("Unlimited"));

        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwPlayLength), text);
        if (anPlayLengths[i] == (int) nDefaultLength)
            gtk_combo_box_set_active(GTK_COMBO_BOX(pwPlayLength), i);
        g_free(text);
    }
    if (gtk_combo_box_get_active(GTK_COMBO_BOX(pwPlayLength)) < 0)
        gtk_combo_box_set_active(GTK_COMBO_BOX(pwPlayLength), 3);
    gtk_box_pack_start(GTK_BOX(row), PlayOption(_("Match length"), pwPlayLength), FALSE, FALSE, 0);

    pwPlayDice = gtk_combo_box_text_new();
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwPlayDice), _("Normal"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwPlayDice), _("Shark Bite"));
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pwPlayDice), _("Re-roll"));
    gtk_combo_box_set_active(GTK_COMBO_BOX(pwPlayDice), fSharkBite ? 1 : fReroll ? 2 : 0);
    gtk_box_pack_start(GTK_BOX(row), PlayOption(_("Dice"), pwPlayDice), FALSE, FALSE, 0);

    pwPlayCube = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(pwPlayCube), fCubeUse != 0);
    gtk_box_pack_start(GTK_BOX(row), PlayOption(_("Cube"), pwPlayCube), FALSE, FALSE, 0);

    pwPlayAnalyze = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(pwPlayAnalyze), fAnalyzeAfterMatch != 0);
    g_signal_connect(pwPlayAnalyze, "state-set", G_CALLBACK(PlayAnalyzeToggled), NULL);
    gtk_box_pack_start(GTK_BOX(row), PlayOption(_("Analyze after match"), pwPlayAnalyze), FALSE, FALSE, 0);

    pwPlayJacoby = gtk_switch_new();
    gtk_switch_set_active(GTK_SWITCH(pwPlayJacoby), fJacoby != 0);
    pwPlayJacobyRow = PlayOption(_("Jacoby"), pwPlayJacoby);
    gtk_box_pack_start(GTK_BOX(row), pwPlayJacobyRow, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(sbox), row, FALSE, FALSE, 0);

    pwPlayAnalyzeText = gtk_label_new("");
    gtk_widget_set_halign(pwPlayAnalyzeText, GTK_ALIGN_START);
    gtk_style_context_add_class(gtk_widget_get_style_context(pwPlayAnalyzeText), "gnubg-playcard-text");
    gtk_box_pack_start(GTK_BOX(sbox), pwPlayAnalyzeText, FALSE, FALSE, 0);
    PlayAnalyzeToggled(GTK_SWITCH(pwPlayAnalyze), fAnalyzeAfterMatch != 0, NULL);

    btn = gtk_button_new_with_label(_("Start match"));
    gtk_style_context_add_class(gtk_widget_get_style_context(btn), "suggested-action");
    gtk_widget_set_halign(btn, GTK_ALIGN_END);
    g_signal_connect(btn, "clicked", G_CALLBACK(PlayStartMatchClicked), NULL);
    gtk_box_pack_start(GTK_BOX(sbox), btn, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(page), strip, FALSE, FALSE, 0);

    /* show the Jacoby row's contents now; no_show_all keeps the main window's show_all from showing the
     * row again when it is hidden */
    gtk_widget_show_all(pwPlayJacobyRow);
    gtk_widget_set_no_show_all(pwPlayJacobyRow, TRUE);
    g_signal_connect(pwPlayLength, "changed", G_CALLBACK(PlayLengthChanged), NULL);
    PlayLengthChanged(GTK_COMBO_BOX(pwPlayLength), NULL);
    gtk_style_context_add_class(gtk_widget_get_style_context(strip), "gnubg-playstrip");
    return outer;
}

static GtkWidget *
CreateStartPage(void)
{
    GtkWidget *overlay = gtk_overlay_new();
    GtkWidget *base = gtk_drawing_area_new();
    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *row, *label;
    gchar *path = BuildFilename("start_bg.png");

    /* the picture (it already contains the logo and the slogan) fills the whole page */
    if (g_file_test(path, G_FILE_TEST_EXISTS))
        pbStartBackground = gdk_pixbuf_new_from_file(path, NULL);
    g_free(path);
    g_signal_connect(base, "draw", G_CALLBACK(StartBackgroundDraw), NULL);
    gtk_container_add(GTK_CONTAINER(overlay), base);

    /* the buttons, below the slogan at the left */
    gtk_widget_set_halign(content, GTK_ALIGN_START);
    gtk_widget_set_valign(content, GTK_ALIGN_END);
    gtk_widget_set_margin_start(content, 250);
    gtk_widget_set_margin_bottom(content, 60);

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_box_pack_start(GTK_BOX(row), StartBigButton(_("Play"), _("vs Computer / Bots"), FALSE,
                                                    G_CALLBACK(StartPlayClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), StartBigButton(_("Analyze"), _("Open a saved match"), FALSE,
                                                    G_CALLBACK(StartAnalyzeClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), StartBigButton(_("Career"), _("Elo, leagues,\ntournaments, titles"), TRUE,
                                                    G_CALLBACK(StartLockedClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), StartBigButton(_("Training"), _("Puzzles and\npersonal coaching"), TRUE,
                                                    G_CALLBACK(StartLockedClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(content), row, FALSE, FALSE, 0);

    label = gtk_label_new(_("Career and Training are coming soon."));
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_widget_set_margin_top(label, 10);
    gtk_style_context_add_class(gtk_widget_get_style_context(label), "gnubg-start-note");
    gtk_box_pack_start(GTK_BOX(content), label, FALSE, FALSE, 0);

    row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_margin_top(row, 36);
    gtk_box_pack_start(GTK_BOX(row), StartSmallButton(_("Settings"), G_CALLBACK(StartSettingsClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), StartSmallButton(_("Help"), G_CALLBACK(StartHelpClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(row), StartSmallButton(_("About"), G_CALLBACK(StartAboutClicked)), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(content), row, FALSE, FALSE, 0);

    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), content);

    /* Quit, alone in the bottom right corner (the same as Ctrl+Q: it asks first when a match is open) */
    {
        GtkWidget *quit = StartSmallButton(_("Quit"), G_CALLBACK(StartQuitClicked));

        gtk_widget_set_halign(quit, GTK_ALIGN_END);
        gtk_widget_set_valign(quit, GTK_ALIGN_END);
        gtk_widget_set_margin_end(quit, 40);
        gtk_widget_set_margin_bottom(quit, 60);
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), quit);
    }
    return overlay;
}

static void
LeftMenuToStartClicked(GtkWidget * UNUSED(pw), gpointer UNUSED(p))
{
    /* (a match between two computers is not asked about: once stopped it cannot be continued) */
    if (plGame && !GTKInReviewMode() && (ap[0].pt == PLAYER_HUMAN || ap[1].pt == PLAYER_HUMAN)) {
        /* a match exists (playing, between games, a pasted position...; not the analysis view of a finished match or
         * an opened file): there is no way back to it from the start screen, so ask first */
        GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(pwMain), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                                GTK_BUTTONS_NONE, "%s", _("Leave this match?"));
        int res;

        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s",
                                                 _("Your match isn't saved. You can't come back to it from the start screen."));
        gtk_dialog_add_button(GTK_DIALOG(dlg), _("Cancel"), GTK_RESPONSE_CANCEL);
        gtk_dialog_add_button(GTK_DIALOG(dlg), _("Leave"), GTK_RESPONSE_NO);
        gtk_dialog_add_button(GTK_DIALOG(dlg), _("Save and leave"), GTK_RESPONSE_YES);
        gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_YES);
        res = gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);

        if (res == GTK_RESPONSE_YES)
            GTKSave(NULL, 0, NULL);
        else if (res != GTK_RESPONSE_NO)
            return;
        MatchLeftOnPurpose();   /* the answer was given here: a new match does not ask again */
    } else if (plGame && !GTKInReviewMode())
        MatchLeftOnPurpose();   /* a stopped match between computers is left for good: a new match does not ask */
    else if (plGame && fReviewUnsaved) {
        /* the analysis view of a finished match that was played here and never saved (an opened file or a saved
         * match is not asked about) */
        GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(pwMain), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                                GTK_BUTTONS_NONE, "%s", _("Save the match?"));
        int res;

        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s",
                                                 _("Your match isn't saved. You can't come back to it from the start screen."));
        gtk_dialog_add_button(GTK_DIALOG(dlg), _("Cancel"), GTK_RESPONSE_CANCEL);
        gtk_dialog_add_button(GTK_DIALOG(dlg), _("Leave without saving"), GTK_RESPONSE_NO);
        gtk_dialog_add_button(GTK_DIALOG(dlg), _("Save"), GTK_RESPONSE_YES);
        gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_YES);
        res = gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);

        if (res == GTK_RESPONSE_YES) {
            GTKSave(NULL, 0, NULL);
            if (fReviewUnsaved)
                return;         /* the save window was cancelled (or failed): stay in the match */
        } else if (res != GTK_RESPONSE_NO)
            return;
        MatchLeftOnPurpose();   /* the answer was given here: a new match does not ask again */
    }
    GTKShowStartPage();
}

/* "Analyze this position" of the position editor: the edited position is opened as a new match (the same as pasting
 * its IDs) and analysed with Hint: the best moves for the dice that were set, or the cube decision when there are none.
 * The match that was on the screen is closed (a saved file is not touched), so the user is asked first. */
extern void
GTKEditAnalyze(void)
{
    BoardData *bd = BOARD(pwBoard)->board_data;
    char szID[160], szMsg[200], szKeep0[MAX_NAME_LEN], szKeep1[MAX_NAME_LEN], *sz;
    int fUnsaved = plGame && ((!GTKInReviewMode() && (ap[0].pt == PLAYER_HUMAN || ap[1].pt == PLAYER_HUMAN))
                              || fReviewUnsaved);

    if (!board_edit_make_id(bd, szID, sizeof szID, szMsg, sizeof szMsg)) {
        GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(pwMain), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
                                                "%s", "This position cannot be analyzed yet.");

        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s", szMsg);
        gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);
        return;
    }

    if (plGame) {
        GtkWidget *dlg = gtk_message_dialog_new(GTK_WINDOW(pwMain), GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                                                GTK_BUTTONS_NONE, "%s", "Analyze this position?");
        int res;

        gtk_message_dialog_format_secondary_text(GTK_MESSAGE_DIALOG(dlg), "%s", fUnsaved ?
                                                 "The position opens as a new match, so the match you are looking at is closed. Your match isn't saved."
                                                 : "The position opens as a new match, so the match you are looking at is closed. A file you saved is not changed.");
        gtk_dialog_add_button(GTK_DIALOG(dlg), "Cancel", GTK_RESPONSE_CANCEL);
        if (fUnsaved) {
            gtk_dialog_add_button(GTK_DIALOG(dlg), "Analyze without saving", GTK_RESPONSE_NO);
            gtk_dialog_add_button(GTK_DIALOG(dlg), "Save and analyze", GTK_RESPONSE_YES);
            gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_YES);
        } else {
            gtk_dialog_add_button(GTK_DIALOG(dlg), "Analyze", GTK_RESPONSE_YES);
            gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_YES);
        }
        res = gtk_dialog_run(GTK_DIALOG(dlg));
        gtk_widget_destroy(dlg);

        if (res == GTK_RESPONSE_YES && fUnsaved) {
            GTKSave(NULL, 0, NULL);
            if (fReviewUnsaved)
                return;         /* the save window was cancelled (or failed): stay in the editor */
        } else if (res != GTK_RESPONSE_YES && res != GTK_RESPONSE_NO)
            return;
        MatchLeftOnPurpose();   /* the answer was given here: the new match does not ask again */
    }

    ToolbarEditStop(FALSE);

    /* keep the player names (e.g. the bot the user chose): an ID only sets a position / match state */
    g_strlcpy(szKeep0, ap[0].szName, sizeof(szKeep0));
    g_strlcpy(szKeep1, ap[1].szName, sizeof(szKeep1));
    sz = g_strdup_printf("set gnubgid %s", szID);
    UserCommand(sz);
    g_free(sz);
    g_strlcpy(ap[0].szName, szKeep0, sizeof(ap[0].szName));
    g_strlcpy(ap[1].szName, szKeep1, sizeof(ap[1].szName));
    GTKSet(ap);

    UserCommand("hint");
}
#endif

static void
CreateMainWindow(void)
{
    GtkWidget *pwOuter, *pwVbox, *pwHbox, *pwHbox2, *pwHandle, *pwPanelHbox, *pwStopButton, *idMenu, *menu_item, *pwFrame;
    GtkTargetEntry fileDrop = { "text/uri-list", GTK_TARGET_OTHER_APP, 1 };
    GError *error = NULL;
    GtkActionGroup *action_group;

    pwMain = gtk_window_new(GTK_WINDOW_TOPLEVEL);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_style_context_add_class(
        gtk_widget_get_style_context(pwMain), "gnubg-main");
#endif

    gtk_window_maximize(GTK_WINDOW(pwMain));
    SetPanelWidget(WINDOW_MAIN, pwMain);
    gtk_window_set_role(GTK_WINDOW(pwMain), "main");
    gtk_window_set_type_hint(GTK_WINDOW(pwMain), GDK_WINDOW_TYPE_HINT_NORMAL);
    gtk_window_set_title(GTK_WINDOW(pwMain), "SHARK");
    /* Enable dropping of files on to main window */
    gtk_drag_dest_set(pwMain, GTK_DEST_DEFAULT_ALL, &fileDrop, 1, GDK_ACTION_DEFAULT);
    g_signal_connect(G_OBJECT(pwMain), "drag_data_received", G_CALLBACK(FileDragDropped), NULL);

#if GTK_CHECK_VERSION(3,0,0)
    pwVbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVbox = gtk_vbox_new(FALSE, 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    /* left menu (added below, once the actions exist) | everything else */
    pwOuter = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    pwStack = gtk_stack_new();
    gtk_container_add(GTK_CONTAINER(pwMain), pwStack);
    gtk_widget_show(pwOuter);   /* the game page is the visible page while the program starts up */
    gtk_stack_add_named(GTK_STACK(pwStack), pwOuter, "game");
    gtk_box_pack_end(GTK_BOX(pwOuter), pwVbox, TRUE, TRUE, 0);
#else
    pwOuter = NULL;
    gtk_container_add(GTK_CONTAINER(pwMain), pwVbox);
#endif

    puim = gtk_ui_manager_new();

    action_group = gtk_action_group_new("Actions");
    gtk_action_group_set_translation_domain(action_group, GETTEXT_PACKAGE);
    gtk_action_group_add_actions(action_group, actionEntries, G_N_ELEMENTS(actionEntries), NULL);
    gtk_action_group_add_toggle_actions(action_group, toggleActionEntries, G_N_ELEMENTS(toggleActionEntries), NULL);
    gtk_action_group_add_radio_actions(action_group, toolbarRadioActionEntries, G_N_ELEMENTS(toolbarRadioActionEntries),
                                       0, GENERIC_RADIO_CALLBACK_FROMID(VIEW_TOOLBAR_ICONSONLY), NULL);
    gtk_action_group_add_radio_actions(action_group, setTurnRadioActionEntries, G_N_ELEMENTS(setTurnRadioActionEntries),
                                       0, CMD_RADIO_CALLBACK_FROMID(CMD_SET_TURN_0), NULL);
    gtk_ui_manager_insert_action_group(puim, action_group, 0);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_box_pack_start(GTK_BOX(pwOuter), CreateLeftMenu(action_group), FALSE, FALSE, 0);
    pagMainActions = action_group;
    gtk_stack_add_named(GTK_STACK(pwStack), CreateStartPage(), "start");
    gtk_stack_add_named(GTK_STACK(pwStack), CreatePlayPage(), "play");
    gtk_stack_add_named(GTK_STACK(pwStack), CreateBotsPage(), "bots");
    gtk_stack_add_named(GTK_STACK(pwStack), CreateCustomPage(), "custom");
#endif

    gtk_ui_manager_add_ui_from_string(puim, GNUBG_MAIN_UI, -1, &error);
    if (error) {
        g_warning(_("Cannot load UI: %s"), error->message);
        g_error_free(error);
        error = NULL;
    }
#if defined(USE_BOARD3D)
    gtk_ui_manager_add_ui_from_string(puim, UIADDITIONS3D, -1, &error);
    if (error) {
        g_warning(_("Cannot load UI: %s"), error->message);
        g_error_free(error);
        error = NULL;
    }
#endif
    /* Bind the accelerators */
    gtk_window_add_accel_group(GTK_WINDOW(pwMain), pagMain = gtk_ui_manager_get_accel_group(puim));

#if GTK_CHECK_VERSION(3,0,0)
    pwHandle = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwHandle = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwVbox), pwHandle, FALSE, FALSE, 0);
    pwMenuBar = gtk_ui_manager_get_widget(puim, "/MainMenu");
    gtk_container_add(GTK_CONTAINER(pwHandle), pwMenuBar);
#if GTK_CHECK_VERSION(3,0,0)
    /* The classic GNU menu bar is hidden (its accelerators keep working). Only a developer can show it again
     * (Ctrl+Shift+F10, or "set gui classicmenu on"); then it stands in its own row BELOW the Shark toolbar, so it never
     * pushes the Shark buttons away.  Other code shows and hides the bar's parent (full screen, docked panels):
     * whenever it is shown without the setting it is hidden again. */
    pwMenuHandle = pwHandle;
    gtk_widget_set_no_show_all(pwMenuHandle, TRUE);
    g_signal_connect(pwMenuHandle, "show", G_CALLBACK(ClassicMenuShown), NULL);
    gtk_widget_set_visible(pwMenuHandle, fGUIClassicMenu != 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwHandle = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwHandle = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwVbox), pwHandle, FALSE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(pwHandle), pwToolbar = ToolbarNew());
    SetToolbarStyle(nToolbarStyle);
#if GTK_CHECK_VERSION(3,0,0)
    {
        /* the menu bar row goes below the toolbar row */
        GList *kids = gtk_container_get_children(GTK_CONTAINER(pwVbox)), *l;
        int idx = 0;

        for (l = kids; l && l->data != (gpointer) pwHandle; l = l->next)
            idx++;
        g_list_free(kids);
        gtk_box_reorder_child(GTK_BOX(pwVbox), pwMenuHandle, idx);
        gtk_accel_group_connect(pagMain, GDK_KEY_F11, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE,
                                g_cclosure_new(G_CALLBACK(DeveloperAccel), NULL, NULL));
    }
#endif

#if GTK_CHECK_VERSION(3,0,0) && !GTK_CHECK_VERSION(4,0,0)
    /* Edit position: the panel with the tools, shown above the board only while a position is edited */
    box_append_compat(GTK_BOX(pwVbox), board_edit_panel_new(), FALSE, FALSE, 0);
#endif

#if GTK_CHECK_VERSION(3,0,0)
    pwGameBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwGameBox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwVbox), pwGameBox, TRUE, TRUE, 0);
#if GTK_CHECK_VERSION(3,0,0)
    hpaned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
#else
    hpaned = gtk_hpaned_new();
#endif
    box_append_compat(GTK_BOX(pwVbox), hpaned, TRUE, TRUE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwPanelGameBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwPanelGameBox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_paned_pack1(GTK_PANED(hpaned), pwPanelGameBox, TRUE, TRUE);
    gtk_container_add(GTK_CONTAINER(pwPanelGameBox), pwEventBox = gtk_event_box_new());
    gtk_event_box_set_visible_window(GTK_EVENT_BOX(pwEventBox), FALSE);

    gtk_container_add(GTK_CONTAINER(pwEventBox), pwBoard = board_new(GetMainAppearance(), FALSE));
    g_signal_connect(G_OBJECT(pwEventBox), "button-press-event", G_CALLBACK(board_button_press),
                     BOARD(pwBoard)->board_data);

#if GTK_CHECK_VERSION(3,0,0)
    pwPanelHbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwPanelHbox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_paned_pack2(GTK_PANED(hpaned), pwPanelHbox, FALSE, FALSE);
#if GTK_CHECK_VERSION(3,0,0)
    pwPanelVbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
#else
    pwPanelVbox = gtk_vbox_new(FALSE, 1);
#endif
    box_append_compat(GTK_BOX(pwPanelHbox), pwPanelVbox, TRUE, TRUE, 0);

    /* Do this so that the menu is packed now instead of in the idle loop */
    gtk_ui_manager_ensure_update(puim);

    DockPanels();
#if GTK_CHECK_VERSION(3,0,0)
    pwPanelPane = pwPanelHbox;
    /* always as wide as when an analysis is shown: otherwise the quality marks at the right end of the
     * game record are pushed out of sight until the pane happens to grow */
    gtk_widget_set_size_request(pwPanelPane, 560, -1);
    /* the right panel is one piece: game record on top and analysis below, always both shown */
    {
        const char *panelActions[] = { "PanelGameRecordAction", "PanelAnalysisAction" };
        size_t i;
        for (i = 0; i < G_N_ELEMENTS(panelActions); i++) {
            GtkToggleAction *ta = GTK_TOGGLE_ACTION(gtk_action_group_get_action(action_group, panelActions[i]));
            if (ta && !gtk_toggle_action_get_active(ta))
                gtk_toggle_action_set_active(ta, TRUE);
        }
    }
#endif

    /* Status bar */

#if GTK_CHECK_VERSION(3,0,0)
    pwHbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwHbox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwVbox), pwHbox, FALSE, FALSE, 0);

    box_append_compat(GTK_BOX(pwHbox), pwStatus = gtk_statusbar_new(), TRUE, TRUE, 0);

    gtk_statusbar_set_has_resize_grip(GTK_STATUSBAR(pwStatus), FALSE);
    /* It's a bit naughty to access pwStatus->label, but its default alignment
     * is ugly, and GTK gives us no other way to change it. */
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(get_statusbar_label(GTK_STATUSBAR(pwStatus)), GTK_ALIGN_START);
    gtk_widget_set_valign(get_statusbar_label(GTK_STATUSBAR(pwStatus)), GTK_ALIGN_CENTER);
#else
    gtk_misc_set_alignment(GTK_MISC(get_statusbar_label(GTK_STATUSBAR(pwStatus))), 0, 0.5);
#endif

    idOutput = gtk_statusbar_get_context_id(GTK_STATUSBAR(pwStatus), "gnubg output");
    idProgress = gtk_statusbar_get_context_id(GTK_STATUSBAR(pwStatus), "progress");
    g_signal_connect(G_OBJECT(pwStatus), "text-popped", G_CALLBACK(TextPopped), NULL);

    idMenu = gtk_menu_new();

    menu_item = gtk_menu_item_new_with_label(_("Copy SHARK ID"));
    gtk_menu_shell_append(GTK_MENU_SHELL(idMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(CopyIDs), NULL);

    menu_item = gtk_menu_item_new_with_label(_("Paste SHARK ID"));
    gtk_menu_shell_append(GTK_MENU_SHELL(idMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(PasteIDs), NULL);

    pwIDBox = gtk_event_box_new();
    box_append_compat(GTK_BOX(pwHbox), pwIDBox, FALSE, FALSE, 0);

#if GTK_CHECK_VERSION(3,0,0)
    pwHbox2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwHbox2 = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(pwIDBox), pwHbox2);

    box_append_compat(GTK_BOX(pwHbox2), gtk_label_new("SHARK ID:"), FALSE, FALSE, 0);
    pwFrame = gtk_frame_new(NULL);
    box_append_compat(GTK_BOX(pwHbox2), pwFrame, FALSE, FALSE, 0);

    pwGnubgID = gtk_label_new("");
    gtk_container_add(GTK_CONTAINER(pwFrame), pwGnubgID);
    gtk_container_set_border_width(GTK_CONTAINER(pwFrame), 2);

    gtk_widget_set_tooltip_text(pwIDBox, _("This is a unique id for this position."
                                           " Ctrl+C copies the current ID and Ctrl+V pastes an ID from the clipboard."));
    g_signal_connect(G_OBJECT(pwIDBox), "button-press-event", G_CALLBACK(ContextMenu), idMenu);
    /* the "GNUbg ID: ..." text is not shown any more (Ctrl+C / Ctrl+V still copy and paste the ID) */
    gtk_widget_set_no_show_all(pwIDBox, TRUE);
    gtk_widget_hide(pwIDBox);

    pwStop = gtk_event_box_new();
    pwStopButton = gtk_event_box_new();
    gtk_container_add(GTK_CONTAINER(pwStop), pwStopButton);
    gtk_style_context_add_class(gtk_widget_get_style_context(pwStopButton), "gnubg-stopbutton");
    gtk_widget_set_tooltip_text(pwStopButton, _("Stop: interrupts the current process (for example a match between two computers)"));
#if GTK_CHECK_VERSION(3,0,0)
    /* a red "Stop" button at the right end of the toolbar (red while a process runs, pale otherwise) */
    {
        GtkWidget *pwStopLabel = gtk_label_new(_("Stop"));
        GtkToolItem *tiStop = gtk_tool_item_new();
        GtkWidget *pwRealToolbar = g_object_get_data(G_OBJECT(pwToolbar), "real_toolbar");

        gtk_style_context_add_class(gtk_widget_get_style_context(pwStopLabel), "gnubg-stoplabel");
        gtk_container_add(GTK_CONTAINER(pwStopButton), pwStopLabel);
        gtk_widget_set_valign(pwStop, GTK_ALIGN_CENTER);
        g_object_set_data(G_OBJECT(tiStop), "always_icon", GINT_TO_POINTER(TRUE));
        /* the maximised window is 8 px wider than the screen on each side on Windows: keep the red button inside */
        gtk_widget_set_margin_end(GTK_WIDGET(tiStop), 12);
        gtk_container_add(GTK_CONTAINER(tiStop), pwStop);
        gtk_widget_show_all(GTK_WIDGET(tiStop));
        gtk_toolbar_insert(GTK_TOOLBAR(pwRealToolbar), tiStop, -1);
    }
#else
    gtk_container_add(GTK_CONTAINER(pwStopButton),
                      gtk_image_new_from_icon_name("process-stop", GTK_ICON_SIZE_SMALL_TOOLBAR));
    box_append_compat(GTK_BOX(pwHbox), pwStop, FALSE, FALSE, 2);
#endif
    g_signal_connect(G_OBJECT(pwStop), "button-press-event", G_CALLBACK(StopNotButton), NULL);
    g_signal_connect(G_OBJECT(pwStopButton), "button-press-event", G_CALLBACK(Stop), NULL);
    gtk_widget_set_sensitive(pwStop, FALSE);
    pwGrab = pwStop;

    box_append_compat(GTK_BOX(pwHbox), pwProgress = gtk_progress_bar_new(), FALSE, FALSE, 0);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pwProgress), 0.0);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(pwProgress), TRUE);
#endif
    /* This is a kludge to work around an ugly bug in GTK: we don't want to
     * show text in the progress bar yet, but we might later.  So we have to
     * pretend we want text in order to be sized correctly, and then set the
     * format string to something so we don't get the default text. */
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(pwProgress), " ");

    g_signal_connect(G_OBJECT(pwMain), "configure_event", G_CALLBACK(configure_event), NULL);
#if ! GTK_CHECK_VERSION(3,0,0)
    g_signal_connect(G_OBJECT(pwMain), "size-request", G_CALLBACK(MainSize), NULL);
#endif
    g_signal_connect(G_OBJECT(pwMain), "delete_event", G_CALLBACK(main_delete), NULL);
    g_signal_connect(G_OBJECT(pwMain), "destroy", G_CALLBACK(gtk_main_quit), NULL);
}

#if !defined(WIN32)
/* g_object_unref() with suitable signature to pass it to g_list_foreach() */
static inline void
my_g_object_unref(gpointer data, gpointer UNUSED(user_data))
{
    g_object_unref(data);
}
#endif

static void
gnubg_set_default_icon(void)
{
    /* win32 uses the ico file for this */
    /* adapted from pidgin */
#if !defined(WIN32)
    GList *icons = NULL;
    GdkPixbuf *icon = NULL;
    struct {
        const char *dir;
        const char *fn;
    } is[] = {
        {
        "16x16", "gnubg.png"}, {
        "24x24", "gnubg.png"}, {
        "32x32", "gnubg.png"}, {
        "48x48", "gnubg.png"}
    };

    for (guint i = 0; i < G_N_ELEMENTS(is); i++) {
        char *ip = g_build_filename(getDataDir(), "icons", "hicolor", is[i].dir, "apps", is[i].fn, NULL);
        icon = gdk_pixbuf_new_from_file(ip, NULL);
        g_free(ip);
        if (icon)
            icons = g_list_append(icons, icon);
        /* fail silently */

    }
    gtk_window_set_default_icon_list(icons);

    g_list_foreach(icons, my_g_object_unref, NULL);
    g_list_free(icons);
#endif
}

#if GTK_CHECK_VERSION(3,0,0)
static void
ApplyDefaultCss(void)
{
    GtkCssProvider *cssProvider;
    char *cssPath;
    GError *error = NULL;

    cssProvider = gtk_css_provider_new();
    if (cssProvider == NULL)
        return;

    cssPath = BuildFilename("gnubg.css");

    if (!gtk_css_provider_load_from_path(cssProvider, cssPath, &error)) {
        g_warning("Failed to load CSS from %s: %s",
                  cssPath,
                  error ? error->message : "unknown error");
        g_clear_error(&error);
    }

    gtk_style_context_add_provider_for_screen(gtk_window_get_screen(GTK_WINDOW(pwMain)),
                                              GTK_STYLE_PROVIDER(cssProvider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    g_free(cssPath);
    g_object_unref(G_OBJECT(cssProvider));
}
#endif

extern void
InitGTK(int *argc, char ***argv)
{
    char *sz;
    GdkAtom cb;

#if ! GTK_CHECK_VERSION(3,0,0)
    sz = BuildFilename("gnubg.gtkrc");
    gtk_rc_add_default_file(sz);
    g_free(sz);

    sz = g_build_filename(szHomeDirectory, "gnubg.gtkrc", NULL);
    gtk_rc_add_default_file(sz);
    g_free(sz);
#endif

    sz = g_build_filename(szHomeDirectory, "gnubgmenurc", NULL);
    gtk_accel_map_load(sz);
    g_free(sz);

    fX = gtk_init_check(argc, argv);
    if (!fX)
        return;

    gnubg_stock_init();

#if GTK_CHECK_VERSION(3,14,0)
    gnubg_resource_init();
#endif

#if defined(USE_BOARD3D)
    widget3dValid = InitGTK3d(argc, argv);
#endif

    gnubg_set_default_icon();

    CreateMainWindow();
#if GTK_CHECK_VERSION(3,0,0)
    ApplyDefaultCss();
#endif

    /*Create string for handling messages from output* functions */
    output_str = g_string_new(NULL);

    cb = gdk_atom_intern("CLIPBOARD", TRUE);
    clipboard = gtk_clipboard_get(cb);
}

enum { RE_NONE, RE_LANGUAGE_CHANGE };

static int reasonExited;

extern void
RunGTK(GtkWidget * pwSplash, char *commands, char *python_script, char *match)
{
#if defined(USE_BOARD3D)
    /* Use 1st predefined board settings if none have been loaded */
    Default3dSettings(BOARD(pwBoard)->board_data);
#endif

    do {
        reasonExited = RE_NONE;

        GTKSet(&ms.fCubeOwner);
        GTKSet(&ms.nCube);
        GTKSet(ap);
        GTKSet(&ms.fTurn);
        GTKSet(&ms.gs);
        GTKSet(&ms.fJacoby);

        PushSplash(pwSplash, _("Rendering"), _("Board"));

        GTKAllowStdin();

        if (fTTY) {
#if defined(HAVE_LIB_READLINE)
            fReadingCommand = TRUE;
            rl_callback_handler_install(FormatPrompt(), ProcessInput);
            atexit(rl_callback_handler_remove);
#else
            Prompt();
#endif
        }

        /* Show everything */
        gtk_widget_show_all(pwMain);
#if GTK_CHECK_VERSION(3,0,0)
        GTKScheduleStartPage(); /* open with the start screen once starting up is finished */
#endif

        GTKSet(&fShowIDs);

        /* Set the default arrow cursor in the stop window so obvious it can be clicked */
        gdk_window_set_cursor(gtk_widget_get_window(pwStop),
                              gdk_cursor_new_for_display(gtk_widget_get_display(pwStop), GDK_LEFT_PTR));

        SetToolbarStyle(nToolbarStyle);

#if defined(USE_BOARD3D)
        {
            BoardData *bd = BOARD(pwBoard)->board_data;
            BoardData3d *bd3d = bd->bd3d;
            renderdata *prd = bd->rd;

            SetSwitchModeMenuText();
            DisplayCorrectBoardType(bd, bd3d, prd);
        }
#endif

        DestroySplash(pwSplash);
        pwSplash = NULL;

        /* Display any other windows now */
        DisplayWindows();

        /* Make sure some things stay hidden */
        if (!ArePanelsDocked()) {
            gtk_widget_hide(hpaned);
            gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/PanelsMenu/Commentary")));
            gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/HidePanels")));
            gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/RestorePanels")));
        } else {
            if (ArePanelsShowing()) {
                gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/RestorePanels")));
                gtk_widget_hide(pwGameBox);
            } else
                gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/HidePanels")));
        }

        /* Make sure main window is on top */
        gdk_window_raise(gtk_widget_get_window(pwMain));

        /* force update of board; needed to display board correctly if user
         * has special settings, e.g., clockwise or nackgammon */
        ShowBoard();

        if (fToolbarShowing)
            gtk_widget_hide((gtk_ui_manager_get_widget(puim, "/MainMenu/ViewMenu/ToolBarMenu/ShowToolBar")));

        if (fFullScreen) {      /* Change to full screen (but hide warning) */
            fullScreenOnStartup = TRUE;
            FullScreenMode(TRUE);
        } else if (!fToolbarShowing)
            HideToolbar();

        if (match) {
            CommandImportAuto(match);
            g_free(match);
            match = NULL;
        }

        if (commands) {
            CommandLoadCommands(commands);
            g_free(commands);
            commands = NULL;
        }

        if (python_script) {
#if defined(WIN32)
            outputerrf(_
                       ("The Windows GTK interface does not support the '-p' option. Use the command-line interface instead."));
#else
#if defined(USE_PYTHON)
            g_idle_add(python_run_file, g_strdup(python_script));
#endif
#endif
            g_free(python_script);
            python_script = NULL;
        }

        /* initialize by saying there is no analysis running now in the background*/
        if(fBackgroundAnalysis)
             fAnalysisRunning = FALSE;

        gtk_main();

        if (reasonExited == RE_LANGUAGE_CHANGE) {       /* Recreate main window with new language */
            CreateMainWindow();
            setWindowGeometry(WINDOW_MAIN);
        }
    } while (reasonExited != RE_NONE);
}

/* The main window is destroyed so that it can be built again in the new language. Destroying it ends the innermost
 * gtk_main(): that must be the main loop (level 1). When the language is changed from Settings (a dialog with its own
 * loop, and the "Settings saved" message after it) the window used to be destroyed inside that nested loop; only the
 * nested loop ended, the main loop kept running without a main window, and the program could no longer be closed
 * (X, Quit). So the change waits until every dialog has closed. */
static guint idLanguageChange = 0;

static gboolean
LanguageChangeNow(gpointer UNUSED(p))
{
    if (gtk_main_level() > 1 || gtk_grab_get_current() != NULL)
        return G_SOURCE_CONTINUE;   /* a dialog is still open (the new Settings window is modal without its own loop) */

    idLanguageChange = 0;
    if (pwMain && gtk_widget_get_realized(pwMain)) {
        reasonExited = RE_LANGUAGE_CHANGE;
        custom_cell_renderer_invalidate_size(); /* Recalculate widget sizes */
        ClosePanels();
        getWindowGeometry(WINDOW_MAIN);
        DestroyPanel(WINDOW_MAIN);
        GTKGameSelectDestroy();
        pwProgress = NULL;
    }
    return G_SOURCE_REMOVE;
}

extern void
GtkChangeLanguage(void)
{
    setlocale(LC_ALL, "");
    if (pwMain && gtk_widget_get_realized(pwMain) && !idLanguageChange)
        idLanguageChange = g_timeout_add(100, LanguageChangeNow, NULL);
}

extern void
ShowList(char *psz[], const char *szTitle, GtkWidget * parent)
{

    GString *gst = g_string_new(NULL);
    while (*psz)
        g_string_append_printf(gst, "%s\n", *psz++);
    GTKTextWindow(gst->str, szTitle, DT_INFO, parent);
    g_string_free(gst, TRUE);
}

extern void
OK(GtkWidget * pw, int *pf)
{

    if (pf)
        *pf = TRUE;

    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

/*
 * put up a tutor window with a message about how bad the intended
 * play is. Allow selections:
 * Continue (play it anyway)
 * Cancel   (rethink)
 * returns TRUE if play it anyway
 */

static void
TutorEnd(GtkWidget * pw, int *pf)
{
    if (pf)
        *pf = TRUE;

    fTutor = FALSE;
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
TutorHint(GtkWidget * pw, void *UNUSED(unused))
{
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
    UserCommand("hint");
}

static void
TutorRethink(GtkWidget * pw, void *UNUSED(unused))
{
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
    ShowBoard();
}

extern int
GtkTutor(char *sz)
{
    int f = FALSE;
    GtkWidget *pwTutorDialog, *pwOK, *pwCancel, *pwEndTutor, *pwPrompt, *pwHint;

    pwTutorDialog = GTKCreateDialog(_("SHARK - Tutor"),
                                    DT_CUSTOM, NULL, DIALOG_FLAG_MODAL, G_CALLBACK(OK), (void *) &f);

    pwOK = DialogArea(pwTutorDialog, DA_OK);
    gtk_button_set_label(GTK_BUTTON(pwOK), _("Play Anyway"));

    pwCancel = gtk_dialog_add_button(
        GTK_DIALOG(pwTutorDialog), _("Rethink"), 1);
    pwEndTutor = gtk_dialog_add_button(
        GTK_DIALOG(pwTutorDialog), _("End Tutor Mode"), 2);
    pwHint = gtk_dialog_add_button(
        GTK_DIALOG(pwTutorDialog), _("Hint"), 3);

    g_signal_connect(G_OBJECT(pwCancel), "clicked", G_CALLBACK(TutorRethink), (void *) &f);
    g_signal_connect(G_OBJECT(pwEndTutor), "clicked", G_CALLBACK(TutorEnd), (void *) &f);
    g_signal_connect(G_OBJECT(pwHint), "clicked", G_CALLBACK(TutorHint), (void *) &f);

    pwPrompt = gtk_label_new(sz);

#if GTK_CHECK_VERSION(3,0,0)
    g_object_set(pwPrompt, "margin", 8, NULL);
#else
    gtk_misc_set_padding(GTK_MISC(pwPrompt), 8, 8);
#endif
    gtk_label_set_justify(GTK_LABEL(pwPrompt), GTK_JUSTIFY_LEFT);
    gtk_label_set_line_wrap(GTK_LABEL(pwPrompt), TRUE);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwTutorDialog, DA_MAIN)), pwPrompt);

    gtk_window_set_resizable(GTK_WINDOW(pwTutorDialog), FALSE);

    /* This dialog should be REALLY modal -- disable "next turn" idle
     * processing and stdin handler, to avoid reentrancy problems. */
    if (nNextTurn)
        g_source_remove(nNextTurn);

    GTKRunDialog(pwTutorDialog);

    if (nNextTurn)
        nNextTurn = g_idle_add(NextTurnNotify, NULL);

    /* if tutor mode was disabled, update the checklist */
    if (!fTutor) {
        GTKSet((void *) &fTutor);
    }

    return f;
}

static guint nStatusTimer = 0;

static gboolean
StatusExpired(gpointer UNUSED(p))
{
    nStatusTimer = 0;
    if (pwStatus)
        GTKClearStatus();
    return FALSE;
}

/* removes every message of the status bar (new match, or when the message has been there long enough) */
extern void
GTKClearStatus(void)
{
    int n = 0;

    if (!pwStatus)
        return;
    gtk_statusbar_pop(GTK_STATUSBAR(pwStatus), idProgress);
    fFinishedPopping = FALSE;
    do
        gtk_statusbar_pop(GTK_STATUSBAR(pwStatus), idOutput);
    while (!fFinishedPopping && ++n < 50);
}

extern void
GTKOutput(const char *sz)
{
    if (!sz || !*sz)
        return;
    g_string_append(output_str, sz);
}

/* TRUE while the output of a game's end is flushed (play.c OutputGameOver): the text goes to the status bar on one line,
 * never into a message box */
static int fOutputStatusOnly = FALSE;

extern void
GTKOutputStatusOnly(int f)
{
    fOutputStatusOnly = f;
}

extern void
GTKOutputX(void)
{
    gchar *str;
    if (output_str->len == 0)
        return;
    str = g_strchomp(output_str->str);
    if (fOutputStatusOnly) {
        /* one line: the lines are joined, the score table (if any) is skipped */
        gchar **lines = g_strsplit(str, "\n", -1);
        gchar *joined;
        int i;

        for (i = 0; lines[i]; i++)
            g_strstrip(lines[i]);
        joined = g_strjoinv("  ", lines);
        g_strfreev(lines);
        g_string_assign(output_str, joined);
        g_free(joined);
        str = output_str->str;
    }
    if (PanelShowing(WINDOW_MESSAGE)) {
        GtkTextBuffer *buffer;
        GtkTextIter iter;
        buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pwMessageText));
        gtk_text_buffer_get_end_iter(buffer, &iter);
        gtk_text_buffer_insert(buffer, &iter, "\n", -1);
        gtk_text_buffer_insert(buffer, &iter, g_strchomp(str), -1);
        gtk_text_view_scroll_to_mark(GTK_TEXT_VIEW(pwMessageText),
                                     gtk_text_buffer_create_mark(buffer, "last", &iter, FALSE), 0.0, TRUE, 0.0, 1.0);
    } else if (!fOutputStatusOnly && (output_str->len > 80 || strchr(str, '\n'))) {
        GTKMessage(str, DT_INFO);
    } else {
        gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idOutput, str);
        /* a status message is only for the moment: it goes away by itself (it stayed for ever, e.g. "Computer 2-ply
         * moves 1/off." from the match before, or "Player 1 moves clockwise" after the Rotate toggle) */
        if (nStatusTimer)
            g_source_remove(nStatusTimer);
        nStatusTimer = g_timeout_add_seconds(10, StatusExpired, NULL);
    }
    g_string_set_size(output_str, 0);
}

extern void
GTKOutputErr(const char *sz)
{
    GtkTextIter iter;
    GTKMessage(sz, DT_ERROR);

    if (PanelShowing(WINDOW_MESSAGE)) {
        GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pwMessageText));
        gtk_text_buffer_get_end_iter(buffer, &iter);
        gtk_text_buffer_insert(buffer, &iter, sz, -1);
        gtk_text_buffer_insert(buffer, &iter, "\n", -1);
        gtk_text_view_scroll_to_iter(GTK_TEXT_VIEW(pwMessageText), &iter, 0.0, FALSE, 0.0, 1.0);
    }
}

extern void
GTKOutputNew(void)
{
    /* This is horribly ugly, but fFinishedPopping will never be set if
     * the progress bar leaves a message in the status stack.  There should
     * be at most one message, so we get rid of it here. */
    gtk_statusbar_pop(GTK_STATUSBAR(pwStatus), idProgress);

    fFinishedPopping = FALSE;

    do
        gtk_statusbar_pop(GTK_STATUSBAR(pwStatus), idOutput);
    while (!fFinishedPopping);
}

typedef struct {
    GtkWidget *pwCPS, *pwML, *pwGNUvsHuman, *pwHumanHuman, *pwManualDice, *pwTutorMode;
} newwidget;

static GtkWidget *
button_from_image(GtkWidget * pwImage)
{

    GtkWidget *pw = gtk_button_new();

    gtk_container_add(GTK_CONTAINER(pw), pwImage);

    return pw;

}

static void
UpdatePlayerSettings(newwidget * pnw)
{

    int fManDice = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pnw->pwManualDice));
    int fTM = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pnw->pwTutorMode));
    int fCPS = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pnw->pwCPS));
    int fGH = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pnw->pwGNUvsHuman));
    int fHH = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pnw->pwHumanHuman));

    if (!fCPS) {
        if (fGH) {
            UserCommand("set player 0 gnubg");
            UserCommand("set player 1 human");
        }
        if (fHH) {
            UserCommand("set player 0 human");
            UserCommand("set player 1 human");
        }
    }

    /* apply the default names chosen by the user, not the names used in the random previous match */
    strcpy(ap[0].szName, default_names[0]);
    strcpy(ap[1].szName, default_names[1]);

    if ((fManDice) && (rngCurrent != RNG_MANUAL))
        UserCommand("set rng manual");

    if ((!fManDice) && (rngCurrent == RNG_MANUAL))
        UserCommand("set rng mersenne");

    if ((fTM) && (!fTutor))
        UserCommand("set tutor mode on");

    if ((!fTM) && (fTutor))
        UserCommand("set tutor mode off");

    UserCommand("save settings");
}

static void
SettingsPressed(GtkWidget * pw, gpointer UNUSED(data))
{
    GtkWidget *parent = gtk_widget_get_toplevel(pw);

    GTKSetCurrentParent(parent);
    GTKSetOutputParent(parent);

    SetPlayers(NULL, 0, NULL);

    GTKClearOutputParent();
}

static void
ToolButtonPressedMS(GtkWidget * pw, newwidget * pnw)
{
    UpdatePlayerSettings(pnw);
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
    UserCommand("new session");
}

static void
ToolButtonPressed(GtkWidget * pw, newwidget * pnw)
{
    char sz[40];
    int *pi;

    pi = (int *) g_object_get_data(G_OBJECT(pw), "user_data");
    sprintf(sz, "new match %d", *pi);
    UpdatePlayerSettings(pnw);
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
    UserCommand(sz);
}

extern int
edit_new(unsigned int length)
{
    matchstate lms;

    lms.anDice[0] = ms.anDice[0];
    lms.anDice[1] = ms.anDice[1];

    lms.fTurn = lms.fMove = 1;
    lms.fResigned = 0;
    lms.fDoubled = 0;
    if (ms.fCubeOwner == -1)
        lms.fCubeOwner = ms.fCubeOwner;
    else
        lms.fCubeOwner = (ms.fTurn == 1 ? ms.fCubeOwner : !ms.fCubeOwner);
    lms.fCrawford = FALSE;
    lms.fJacoby = fJacoby;
    lms.anScore[0] = lms.anScore[1] = 0;
    lms.nCube = ms.nCube;
    lms.gs = GAME_PLAYING;

    lms.nMatchTo = length;

    CommandSetMatchID(MatchIDFromMatchState(&lms));

    return 0;
}

static void
edit_new_clicked(GtkWidget * pw, newwidget * pnw)
{
    unsigned int length = (unsigned int) gtk_spin_button_get_value(GTK_SPIN_BUTTON(pnw->pwML));
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
    edit_new(length);
    if (!ToolbarIsEditing(NULL))
        click_edit();
}

static GtkWidget *
NewWidget(newwidget * pnw)
{
    int i;
    GtkWidget *pwVbox, *pwHbox, *pwLabel, *pwToolbar2;
    GtkWidget *pwButtons, *pwFrame, *pwVbox2;
    GtkToolItem *pwToolButton;
#if GTK_CHECK_VERSION(3,0,0)
    pwVbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVbox = gtk_vbox_new(FALSE, 0);
#endif
    pwToolbar2 = gtk_toolbar_new();

    gtk_orientable_set_orientation(GTK_ORIENTABLE(pwToolbar2), GTK_ORIENTATION_HORIZONTAL);
    gtk_toolbar_set_style(GTK_TOOLBAR(pwToolbar2), GTK_TOOLBAR_ICONS);
    gtk_toolbar_set_show_arrow(GTK_TOOLBAR(pwToolbar2), FALSE);
    pwFrame = gtk_frame_new(_("Shortcut buttons"));
    box_append_compat(GTK_BOX(pwVbox), pwFrame, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwToolbar2);
    gtk_container_set_border_width(GTK_CONTAINER(pwToolbar2), 4);

    /* Edit button */

#if GTK_CHECK_VERSION(3,14,0)
    GtkWidget *editIcon = gtk_image_new_from_icon_name("gtk-edit",
                                                       GTK_ICON_SIZE_LARGE_TOOLBAR);
    pwToolButton = gtk_tool_button_new(editIcon, "Edit");
#else
    pwToolButton = gtk_tool_button_new_from_stock(GNUBG_STOCK_EDIT);
#endif
    gtk_widget_set_tooltip_text(GTK_WIDGET(pwToolButton), _("Edit position"));
    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar2), pwToolButton, -1);
    g_signal_connect(pwToolButton, "clicked", G_CALLBACK(edit_new_clicked), pnw);

    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar2), gtk_separator_tool_item_new(), -1);

#if GTK_CHECK_VERSION(3,14,0)
    GtkWidget *moneyIcon = gtk_image_new_from_icon_name("new0_24",
                                                        GTK_ICON_SIZE_LARGE_TOOLBAR);
    pwToolButton = gtk_tool_button_new(moneyIcon, NULL);
#else
    pwToolButton = gtk_tool_button_new_from_stock(GNUBG_STOCK_NEW0);
#endif
    gtk_widget_set_tooltip_text(GTK_WIDGET(pwToolButton), _("Start a new money game session"));
    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar2), pwToolButton, -1);
    g_signal_connect(G_OBJECT(pwToolButton), "clicked", G_CALLBACK(ToolButtonPressedMS), pnw);

    gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar2), gtk_separator_tool_item_new(), -1);

    for (i = 1; i < 19; i = i + 2) {
        gchar *sz;
        gchar stock[50];
        int *pi;

        sz = g_strdup_printf(ngettext("Start a new %d point match", "Start a new %d points match", i), i);

#if GTK_CHECK_VERSION(3,14,0)
        sprintf(stock, "new%d_24", i);
        GtkWidget *icon = gtk_image_new_from_icon_name(stock,
                                                       GTK_ICON_SIZE_LARGE_TOOLBAR);
        pwToolButton = gtk_tool_button_new(icon, NULL);
#else
        sprintf(stock, "gnubg-stock-new%d", i);
        pwToolButton = gtk_tool_button_new_from_stock(stock);
#endif

        gtk_widget_set_tooltip_text(GTK_WIDGET(pwToolButton), sz);
        gtk_toolbar_insert(GTK_TOOLBAR(pwToolbar2), pwToolButton, -1);
        gtk_tool_item_set_homogeneous(pwToolButton, FALSE);

        g_free(sz);

        pi = g_malloc(sizeof(int));
        *pi = i;
        g_object_set_data_full(G_OBJECT(pwToolButton), "user_data", pi, g_free);

        g_signal_connect(G_OBJECT(pwToolButton), "clicked", G_CALLBACK(ToolButtonPressed), pnw);
    }

    pwFrame = gtk_frame_new(_("Match settings"));

#if GTK_CHECK_VERSION(3,0,0)
    pwHbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwHbox = gtk_hbox_new(FALSE, 0);
#endif

    pwLabel = gtk_label_new(_("Length:"));
    gtk_label_set_justify(GTK_LABEL(pwLabel), GTK_JUSTIFY_RIGHT);
    pnw->pwML = gtk_spin_button_new_with_range(0, MAXSCORE, 1);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(pnw->pwML), TRUE);

    box_append_compat(GTK_BOX(pwHbox), pwLabel, FALSE, TRUE, 0);
    box_append_compat(GTK_BOX(pwHbox), pnw->pwML, FALSE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwHbox);
    gtk_container_add(GTK_CONTAINER(pwVbox), pwFrame);

    /* Here the simplified player settings starts */

    pwFrame = gtk_frame_new(_("Player settings"));

#if GTK_CHECK_VERSION(3,0,0)
    pwHbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    pwVbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwHbox = gtk_hbox_new(FALSE, 0);
    pwVbox2 = gtk_vbox_new(FALSE, 0);
#endif

    gtk_container_add(GTK_CONTAINER(pwHbox), pwVbox2);

    pnw->pwCPS = gtk_radio_button_new_with_label(NULL, _("Current player settings"));
    box_append_compat(GTK_BOX(pwVbox2), pnw->pwCPS, FALSE, FALSE, 0);

    pnw->pwGNUvsHuman =
        gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pnw->pwCPS), _("SHARK vs. Human"));
    pnw->pwHumanHuman = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(pnw->pwCPS), _("Human vs. Human"));
    box_append_compat(GTK_BOX(pwVbox2), pnw->pwGNUvsHuman, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwVbox2), pnw->pwHumanHuman, FALSE, FALSE, 0);

    pwButtons = gtk_button_new_with_label(_("Modify player settings..."));
    gtk_container_set_border_width(GTK_CONTAINER(pwButtons), 10);

    gtk_container_add(GTK_CONTAINER(pwVbox2), pwButtons);

    g_signal_connect(G_OBJECT(pwButtons), "clicked", G_CALLBACK(SettingsPressed), NULL);

#if GTK_CHECK_VERSION(3,0,0)
    pwVbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVbox2 = gtk_vbox_new(FALSE, 0);
#endif

    gtk_container_add(GTK_CONTAINER(pwHbox), pwVbox2);

    pnw->pwManualDice = gtk_check_button_new_with_label(_("Manual dice"));
    pnw->pwTutorMode = gtk_check_button_new_with_label(_("Tutor mode"));

    box_append_compat(GTK_BOX(pwVbox2), pnw->pwManualDice, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwVbox2), pnw->pwTutorMode, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwHbox);
    gtk_container_add(GTK_CONTAINER(pwVbox), pwFrame);

    return pwVbox;
}

static void
NewOK(GtkWidget * pw, newwidget * pnw)
{
    char sz[40];
    unsigned int Mlength = (unsigned int) gtk_spin_button_get_value(GTK_SPIN_BUTTON(pnw->pwML));

    UpdatePlayerSettings(pnw);

    gtk_widget_destroy(gtk_widget_get_toplevel(pw));

    if (ToolbarIsEditing(NULL))
        click_edit();           /* Come out of editing mode */

    sprintf(sz, "new match %u", Mlength);
    UserCommand(sz);

    GL_SetNames();
}

static void
NewSet(newwidget * pnw)
{
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pnw->pwTutorMode), fTutor);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pnw->pwManualDice), rngCurrent == RNG_MANUAL);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(pnw->pwML), nDefaultLength);
}

extern void
GTKNew(void)
{
    GtkWidget *pwDialog;
    newwidget nw;
    GtkAllocation allocation;

    pwDialog = GTKCreateDialog(_("SHARK - New"), DT_QUESTION, NULL, DIALOG_FLAG_MODAL, G_CALLBACK(NewOK), &nw);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), NewWidget(&nw));
    gtk_widget_get_allocation(pwToolbar, &allocation);
    gtk_widget_set_size_request(pwToolbar, allocation.width, allocation.height);

    gtk_widget_grab_focus(DialogArea(pwDialog, DA_OK));

    NewSet(&nw);

    GTKRunDialog(pwDialog);

}

extern void
SetMET(GtkWidget * UNUSED(pw), gpointer p)
{
    gchar *met_dir = BuildFilename("met");
    gchar *filename = GTKFileSelect(_("Set match equity table"), "*.xml", met_dir, NULL, GTK_FILE_CHOOSER_ACTION_OPEN);
    g_free(met_dir);

    if (filename) {
        gchar *command = g_strconcat("set matchequitytable \"", filename, "\"", NULL);
        UserCommand(command);
        g_free(command);
        g_free(filename);
        /* update filename on option page */
        if (p && gtk_widget_get_visible(p))
            gtk_label_set_text(GTK_LABEL(p), (char *) miCurrent.szFileName);
    }
    UserCommand("save settings");
}

typedef struct {
    int *pfOK;
    evalcontext *precCube, *precCheq;
    movefilter *pmf;
} rolloutpagewidget;

typedef struct {
    int *pfOK;
    GtkWidget *pwCubeful, *pwVarRedn, *pwInitial, *pwRotate, *pwDoLate;
    GtkWidget *pwDoTrunc, *pwCubeEqualChequer, *pwPlayersAreSame;
    GtkWidget *pwTruncEqualPlayer0;
    GtkWidget *pwTruncBearoff2, *pwTruncBearoffOS, *pwTruncBearoffOpts;
    GtkWidget *pwAdjLatePlies, *pwAdjTruncPlies, *pwAdjMinGames;
    GtkWidget *pwDoSTDStop, *pwAdjMaxError;
    GtkWidget *pwJsdDoStop;
    GtkWidget *pwJsdMinGames, *pwJsdAdjMinGames, *pwAdjJsdLimit;
    GtkAdjustment *padjTrials, *padjTruncPlies, *padjLatePlies;
    GtkAdjustment *padjSeed, *padjMinGames, *padjMaxError;
    GtkAdjustment *padjJsdMinGames, *padjJsdLimit;
    GtkWidget *pwMinGames, *pwMaxError, *pwJsdLimit;
} rolloutpagegeneral;

typedef struct {
    rolloutcontext rcRollout;
    rolloutpagegeneral *prwGeneral;
    rolloutpagewidget *prpwPages[4], *prpwTrunc;
    GtkWidget *RolloutNotebook, *frame[2];
    AnalysisDetails *analysisDetails[5];
    int fCubeEqualChequer, fPlayersAreSame, fTruncEqualPlayer0;
    int *pfOK;
    int *psaveAs;
    int *ploadRS;
} rolloutwidget;

/***************************************************************************
 *****
 *****  Change SGF_ROLLOUT_VER in eval.h if rollout settings change
 *****  such that previous .sgf files won't be able to extend rollouts
 *****
 ***************************************************************************/
static void
GetRolloutSettings(GtkWidget * pw, rolloutwidget * prw)
{
    int fCubeEqChequer, fSamePlayers;

    prw->rcRollout.nTrials = (int) gtk_adjustment_get_value(prw->prwGeneral->padjTrials);

    prw->rcRollout.nTruncate = (unsigned short) gtk_adjustment_get_value(prw->prwGeneral->padjTruncPlies);

    prw->rcRollout.fDoTruncate = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoTrunc));

    prw->rcRollout.nSeed = (int) gtk_adjustment_get_value(prw->prwGeneral->padjSeed);

    prw->rcRollout.fCubeful = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwCubeful));

    prw->rcRollout.fVarRedn = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwVarRedn));

    prw->rcRollout.fRotate = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwRotate));

    prw->rcRollout.fInitial = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwInitial));

    prw->rcRollout.fTruncBearoff2 = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwTruncBearoff2));

    prw->rcRollout.fTruncBearoffOS = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwTruncBearoffOS));

    prw->rcRollout.nLate = (unsigned short) gtk_adjustment_get_value(prw->prwGeneral->padjLatePlies);

    prw->rcRollout.fLateEvals = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoLate));

    fCubeEqChequer = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwCubeEqualChequer));

    fSamePlayers = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwPlayersAreSame));

    prw->rcRollout.fStopOnSTD = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoSTDStop));
    prw->rcRollout.nMinimumGames =
        (unsigned int) gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(prw->prwGeneral->pwMinGames));
    prw->rcRollout.rStdLimit = (float) gtk_spin_button_get_value(GTK_SPIN_BUTTON(prw->prwGeneral->pwMaxError));

    prw->rcRollout.fStopOnJsd = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwJsdDoStop));
    prw->rcRollout.nMinimumJsdGames =
        (unsigned int) gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(prw->prwGeneral->pwJsdMinGames));
    prw->rcRollout.rJsdLimit = (float) gtk_spin_button_get_value(GTK_SPIN_BUTTON(prw->prwGeneral->pwJsdLimit));

    /* if the players are the same, copy player 0 settings to player 1 */
    if (fSamePlayers) {
        int p0, p1;

        for (p0 = 0, p1 = 1; p0 < 4; p0 += 2, p1 += 2) {
            memcpy(prw->prpwPages[p1]->precCheq, prw->prpwPages[p0]->precCheq, sizeof(evalcontext));
            memcpy(prw->prpwPages[p1]->precCube, prw->prpwPages[p0]->precCube, sizeof(evalcontext));

            memcpy(prw->prpwPages[p1]->pmf, prw->prpwPages[p0]->pmf,
                   MAX_FILTER_PLIES * MAX_FILTER_PLIES * sizeof(movefilter));
        }
    }

    /* if cube is same as chequer, copy the chequer settings to the
     * cube settings */

    if (fCubeEqChequer) {
        for (int i = 0; i < 4; ++i) {
            memcpy(prw->prpwPages[i]->precCube, prw->prpwPages[i]->precCheq, sizeof(evalcontext));
        }

        memcpy(prw->prpwTrunc->precCube, prw->prpwTrunc->precCheq, sizeof(evalcontext));
    }

    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwTruncEqualPlayer0))) {
        memcpy(prw->prpwTrunc->precCube, prw->prpwPages[0]->precCheq, sizeof(evalcontext));
        memcpy(prw->prpwTrunc->precCheq, prw->prpwPages[0]->precCube, sizeof(evalcontext));
    }

    gtk_widget_destroy(gtk_widget_get_toplevel(pw));

}

static void
SetRolloutsOK(GtkWidget * pw, rolloutwidget * prw)
{
    *prw->pfOK = TRUE;
    GetRolloutSettings(pw, prw);
}

static void
save_rollout_as_clicked(GtkWidget * pw, rolloutwidget * prw)
{
    *prw->psaveAs = TRUE;
    GetRolloutSettings(pw, prw);
}

static void
load_rs_clicked(GtkWidget * pw, rolloutwidget * prw)
{
    *prw->ploadRS = TRUE;
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

/* create one page for rollout settings for play & truncation */

static AnalysisDetails *
RolloutPage(rolloutpagewidget * prpw, const char *title, const int UNUSED(fMoveFilter), GtkWidget ** frameRet)
{
    GtkWidget *pwFrame;
    pwFrame = gtk_frame_new(title);
    if (frameRet)
        *frameRet = pwFrame;

    return CreateEvalSettings(pwFrame, title, prpw->precCheq, prpw->pmf, prpw->precCube, NULL, FALSE, FALSE);
}

static void
LateEvalToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{

    int do_late = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoLate));
    int are_same = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwPlayersAreSame));

    /* turn on/off the late pages */
    gtk_widget_set_sensitive(prw->analysisDetails[2]->pwSettingWidgets, do_late);
    gtk_widget_set_sensitive(prw->analysisDetails[3]->pwSettingWidgets, do_late && !are_same);

    /* turn on/off the ply setting in the general page */
    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwAdjLatePlies), do_late);
}

static void
STDStopToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{
    int do_std_stop = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoSTDStop));

    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwAdjMinGames), do_std_stop);
    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwAdjMaxError), do_std_stop);
}

static void
JsdStopToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{
    int do_jsd_stop = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwJsdDoStop));

    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwJsdAdjMinGames), do_jsd_stop);
    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwAdjJsdLimit), do_jsd_stop);
}

static void
TruncEnableToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{
    int do_trunc = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoTrunc));

    int sameas_p0 = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwTruncEqualPlayer0));

    /* turn on/off the truncation page */
    gtk_widget_set_sensitive(prw->analysisDetails[4]->pwSettingWidgets, do_trunc && !sameas_p0);

    /* turn on/off the truncation ply setting */
    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwAdjTruncPlies), do_trunc);

}

static void
TruncEqualPlayer0Toggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{
    int do_trunc = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoTrunc));
    int sameas_p0 = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwTruncEqualPlayer0));

    prw->fTruncEqualPlayer0 = sameas_p0;
    /* turn on/off the truncation page */
    gtk_widget_set_sensitive(prw->analysisDetails[4]->pwSettingWidgets, do_trunc && !sameas_p0);
}

static void
CubeEqCheqToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{
    int i, are_same = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwCubeEqualChequer));

    prw->fCubeEqualChequer = are_same;

    for (i = 0; i < 5; ++i)
        prw->analysisDetails[i]->cubeDisabled = are_same;
}

static void
CubefulToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{

    int f = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwCubeful));

    gtk_widget_set_sensitive(GTK_WIDGET(prw->prwGeneral->pwTruncBearoffOS), !f);

}

static void
PlayersSameToggled(GtkWidget * UNUSED(pw), rolloutwidget * prw)
{
    int are_same = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwPlayersAreSame));
    int do_late = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoLate));

    prw->fPlayersAreSame = are_same;

    gtk_widget_set_sensitive(prw->analysisDetails[1]->pwSettingWidgets, !are_same);
    gtk_widget_set_sensitive(prw->analysisDetails[3]->pwSettingWidgets, !are_same && do_late);
    prw->analysisDetails[0]->title = are_same ? _("First Play Both") : _("First Play (0) ");
    gtk_frame_set_label(GTK_FRAME(prw->frame[0]), prw->analysisDetails[0]->title);
    prw->analysisDetails[2]->title = are_same ? _("Later Play Both") : _("Later Play (0) ");
    gtk_frame_set_label(GTK_FRAME(prw->frame[1]), prw->analysisDetails[2]->title);
}

/* create the General page for rollouts */

static GtkWidget *
RolloutPageGeneral(rolloutpagegeneral * prpw, rolloutwidget * prw)
{
    GtkWidget *pwPage;
    GtkWidget *pwh, *pwv, *pwHBox;
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwGrid;
#else
    GtkWidget *pwTable;
#endif
    GtkWidget *pwFrame;
    GtkWidget *pwLabel;

#if GTK_CHECK_VERSION(3,0,0)
    pwPage = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwPage = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwPage), 8);

    prpw->padjSeed = GTK_ADJUSTMENT(gtk_adjustment_new((gdouble) prw->rcRollout.nSeed, 0, INT_MAX, 1, 1, 0));
    prpw->padjTrials = GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.nTrials, 1, 36 * 1296 * 1296, 36, 36, 0));

#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh = gtk_hbox_new(FALSE, 8);
#endif
    box_append_compat(GTK_BOX(pwPage), pwh, FALSE, FALSE, 0);

    box_append_compat(GTK_BOX(pwh), pwLabel = gtk_label_new(_("Seed:")), FALSE, FALSE, 4);
    box_append_compat(GTK_BOX(pwh), gtk_spin_button_new(prpw->padjSeed, 1, 0), FALSE, FALSE, 4);

    gtk_widget_set_tooltip_text(pwLabel,
                                _("The seed is a number used to initialise the dice rolls generator. Reusing the same seed allows to reproduce the rollout results. 0 is a special value that leaves SHARK use a random value."));

    gtk_box_pack_end(GTK_BOX(pwh), gtk_spin_button_new(prpw->padjTrials, 36, 0), FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwh), pwLabel = gtk_label_new(_("Trials:")), FALSE, FALSE, 4);

    gtk_widget_set_tooltip_text(pwLabel,
                                _("The number of games to play out; the standard deviation of the results decreases like the square root of the trials number. It is recommended to use a multiple of 36 or 1296."));

    pwFrame = gtk_frame_new(_("Truncation"));
    box_append_compat(GTK_BOX(pwPage), pwFrame, FALSE, FALSE, 0);

    gtk_widget_set_tooltip_text(pwFrame,
                                _("Truncated rollouts are rollouts played to a certain number of moves as opposed to the end of the game or a double/pass cube action. " "They are faster and their results have a lower variance than full rollouts, but their accuracy depends on that of the static evaluation at the truncation point."));

#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh = gtk_hbox_new(FALSE, 8);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwh), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwh);

    prpw->pwDoTrunc = gtk_check_button_new_with_label(_("Truncate Rollouts"));
    box_append_compat(GTK_BOX(pwh), prpw->pwDoTrunc, FALSE, FALSE, 4);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwDoTrunc), prw->rcRollout.fDoTruncate);
    g_signal_connect(G_OBJECT(prpw->pwDoTrunc), "toggled", G_CALLBACK(TruncEnableToggled), prw);

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwAdjTruncPlies = pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    prpw->pwAdjTruncPlies = pwHBox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwh), pwHBox, FALSE, FALSE, 4);

    prpw->padjTruncPlies = GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.nTruncate, 1, 1000, 1, 1, 0));
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_spin_button_new(prpw->padjTruncPlies, 1, 0), FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_label_new(_("Truncate at ply:")), FALSE, FALSE, 4);


    pwFrame = gtk_frame_new(_("Evaluation for later plies"));
    box_append_compat(GTK_BOX(pwPage), pwFrame, FALSE, FALSE, 0);

    gtk_widget_set_tooltip_text(pwFrame,
                                _("It can be useful to use a different (higher) level of evaluation for the first few plies if one thinks that the current position is complex but will quickly evolve into simpler ones that will be adequately handled by a lower level."));

#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh = gtk_hbox_new(FALSE, 8);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwh), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwh);

    prpw->pwDoLate = gtk_check_button_new_with_label(_("Enable separate evaluations "));
    box_append_compat(GTK_BOX(pwh), prpw->pwDoLate, FALSE, FALSE, 4);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoLate), prw->rcRollout.fLateEvals);
    g_signal_connect(G_OBJECT(prw->prwGeneral->pwDoLate), "toggled", G_CALLBACK(LateEvalToggled), prw);

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwAdjLatePlies = pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    prpw->pwAdjLatePlies = pwHBox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwh), pwHBox, FALSE, FALSE, 4);

    prpw->padjLatePlies = GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.nLate, 1, 1000, 1, 1, 0));
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_spin_button_new(prpw->padjLatePlies, 1, 0), FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_label_new(_("Change eval after ply:")), FALSE, FALSE, 4);


    pwFrame = gtk_frame_new(_("Stop when result is accurate"));
    box_append_compat(GTK_BOX(pwPage), pwFrame, FALSE, FALSE, 0);

    /* an hbox for the frame */
#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh = gtk_hbox_new(FALSE, 8);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwh), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwh);

    prpw->pwDoSTDStop = gtk_check_button_new_with_label(_("Stop when SE is small enough "));
    box_append_compat(GTK_BOX(pwh), prpw->pwDoSTDStop, FALSE, FALSE, 4);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwDoSTDStop), prw->rcRollout.fStopOnSTD);
    g_signal_connect(G_OBJECT(prw->prwGeneral->pwDoSTDStop), "toggled", G_CALLBACK(STDStopToggled), prw);
    gtk_widget_set_tooltip_text(prpw->pwDoSTDStop,
                                _("Standard Error (SE) of the candidate play equity is a measure of "
                                  "the accuracy of the current rollout result. "
                                  "If the rollout were to be continued indefinitely, its result would "
                                  "have about 95 chances out of 100 to be in an interval of +/-2 SE "
                                  "around the current result."));

    /* a vbox for the adjusters */
#if GTK_CHECK_VERSION(3,0,0)
    pwv = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwv = gtk_vbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwh), pwv, FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwAdjMinGames = pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    prpw->pwAdjMinGames = pwHBox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwv), pwHBox, TRUE, TRUE, 0);

    prpw->padjMinGames = GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.nMinimumGames, 1, 36 * 1296 * 1296, 36, 36, 0));
    prpw->pwMinGames = gtk_spin_button_new(prpw->padjMinGames, 1, 0);
    gtk_box_pack_end(GTK_BOX(pwHBox), prpw->pwMinGames, FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_label_new(_("Minimum Trials:")), FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwAdjMaxError = pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    prpw->pwAdjMaxError = pwHBox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwv), pwHBox, TRUE, TRUE, 0);

    prpw->padjMaxError = GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.rStdLimit, 0, 1, .0001, .0001, 0));
    prpw->pwMaxError = gtk_spin_button_new(prpw->padjMaxError, .0001, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), prpw->pwMaxError, FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_label_new(_("Equity SE threshold:")), FALSE, FALSE, 4);


    pwFrame = gtk_frame_new(_("Stop when result is clear"));
    box_append_compat(GTK_BOX(pwPage), pwFrame, FALSE, FALSE, 0);

    /* an hbox for the frame */
#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwh = gtk_hbox_new(FALSE, 8);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwh), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwh);

    prpw->pwJsdDoStop = gtk_check_button_new_with_label(_("Stop when JSD margin is high enough"));
    box_append_compat(GTK_BOX(pwh), prpw->pwJsdDoStop, FALSE, FALSE, 4);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prw->prwGeneral->pwJsdDoStop), prw->rcRollout.fStopOnJsd);
    g_signal_connect(G_OBJECT(prw->prwGeneral->pwJsdDoStop), "toggled", G_CALLBACK(JsdStopToggled), prw);
    gtk_widget_set_tooltip_text(prpw->pwJsdDoStop,
                                _("The number of Joint Standard Deviations (JSD) between "
                                  "the current favourite and another candidate decision is a "
                                  "measure of how unlikely continuing the rollout is to "
                                  "change the current result. "
                                  "A candidate trailing by 2.33 JSD has about 1 chance out of 100 to "
                                  "end as winner if the rollout were to be continued indefinitely."));

    /* a vbox for the adjusters */
#if GTK_CHECK_VERSION(3,0,0)
    pwv = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwv = gtk_vbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwh), pwv, FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwJsdAdjMinGames = pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    prpw->pwJsdAdjMinGames = pwHBox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwv), pwHBox, TRUE, TRUE, 0);

    prpw->padjJsdMinGames =
        GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.nMinimumJsdGames, 1, 36 * 1296 * 1296, 36, 36, 0));
    prpw->pwJsdMinGames = gtk_spin_button_new(prpw->padjJsdMinGames, 1, 0);
    gtk_box_pack_end(GTK_BOX(pwHBox), prpw->pwJsdMinGames, FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_label_new(_("Minimum Trials:")), FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwAdjJsdLimit = pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    prpw->pwAdjJsdLimit = pwHBox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_box_pack_end(GTK_BOX(pwv), pwHBox, TRUE, TRUE, 0);

    prpw->padjJsdLimit = GTK_ADJUSTMENT(gtk_adjustment_new(prw->rcRollout.rJsdLimit, 0, 8, .0001, .0001, 0));
    prpw->pwJsdLimit = gtk_spin_button_new(prpw->padjJsdLimit, .0001, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), prpw->pwJsdLimit, FALSE, FALSE, 4);
    gtk_box_pack_end(GTK_BOX(pwHBox), gtk_label_new(_("JSD threshold:")), FALSE, FALSE, 4);


    pwFrame = gtk_frame_new(_("Bearoff Truncation"));
    box_append_compat(GTK_BOX(pwPage), pwFrame, FALSE, FALSE, 0);

    gtk_widget_set_tooltip_text(pwFrame,
        _("Truncating the rollouts when reaching the bearoff databases slightly improves the speed and decrease their variance. " "The first option is totally accurate and should be selected for practical use; the second one can be slightly inaccurate but is useful on average and its use is recommended."));

#if GTK_CHECK_VERSION(3,0,0)
    prpw->pwTruncBearoffOpts = pwv = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
#else
    prpw->pwTruncBearoffOpts = pwv = gtk_vbox_new(FALSE, 8);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwv), 8);
    gtk_container_add(GTK_CONTAINER(pwFrame), pwv);

    prpw->pwTruncBearoff2 =
        gtk_check_button_new_with_label(_("Truncate cubeless and cubeful money at exact bearoff database"));

    box_append_compat(GTK_BOX(pwv), prpw->pwTruncBearoff2, FALSE, FALSE, 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwTruncBearoff2), prw->rcRollout.fTruncBearoff2);

    prpw->pwTruncBearoffOS = gtk_check_button_new_with_label(_("Truncate cubeless at one-sided bearoff database"));

    box_append_compat(GTK_BOX(pwv), prpw->pwTruncBearoffOS, FALSE, FALSE, 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwTruncBearoffOS), prw->rcRollout.fTruncBearoffOS);

#if GTK_CHECK_VERSION(3,0,0)
    pwGrid = gtk_grid_new();
    gtk_grid_set_column_homogeneous(GTK_GRID(pwGrid), TRUE);
    gtk_grid_set_row_homogeneous(GTK_GRID(pwGrid), TRUE);
    gtk_container_add(GTK_CONTAINER(pwPage), pwGrid);
#else
    pwTable = gtk_table_new(2, 2, TRUE);
    gtk_container_add(GTK_CONTAINER(pwPage), pwTable);
#endif

    prpw->pwCubeful = gtk_check_button_new_with_label(_("Cubeful rollout"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), prpw->pwCubeful, 0, 0, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(prpw->pwCubeful, 2);
    gtk_widget_set_margin_end(prpw->pwCubeful, 2);
#else
    gtk_widget_set_margin_left(prpw->pwCubeful, 2);
    gtk_widget_set_margin_right(prpw->pwCubeful, 2);
#endif
    gtk_widget_set_margin_top(prpw->pwCubeful, 2);
    gtk_widget_set_margin_bottom(prpw->pwCubeful, 2);
#else
    gtk_table_attach(GTK_TABLE(pwTable), prpw->pwCubeful, 0, 1, 0, 1, GTK_FILL, GTK_FILL, 2, 2);
#endif

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwCubeful), prw->rcRollout.fCubeful);

    g_signal_connect(G_OBJECT(prpw->pwCubeful), "toggled", G_CALLBACK(CubefulToggled), prw);

    gtk_widget_set_tooltip_text(prpw->pwCubeful,
                                _("A cubeful rollout means that it is using the cube in the rollout. " "It is recommended to enable this option when analyzing cubeful play."));

    prpw->pwVarRedn = gtk_check_button_new_with_label(_("Use variance reduction"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), prpw->pwVarRedn, 1, 0, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(prpw->pwVarRedn, 2);
    gtk_widget_set_margin_end(prpw->pwVarRedn, 2);
#else
    gtk_widget_set_margin_left(prpw->pwVarRedn, 2);
    gtk_widget_set_margin_right(prpw->pwVarRedn, 2);
#endif
    gtk_widget_set_margin_top(prpw->pwVarRedn, 2);
    gtk_widget_set_margin_bottom(prpw->pwVarRedn, 2);
#else
    gtk_table_attach(GTK_TABLE(pwTable), prpw->pwVarRedn, 1, 2, 0, 1, GTK_FILL, GTK_FILL, 2, 2);
#endif

    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwVarRedn), prw->rcRollout.fVarRedn);
    gtk_widget_set_tooltip_text(prpw->pwVarRedn,
                                _("Variance Reduction is a procedure used to considerably increase "
                                  "the accuracy of rollout results. "
                                  "It has a significant cost for 0-ply rollouts "
                                  "(but is still valuable on an accuracy per elapsed-time basis) "
                                  "and is almost free for higher plies. " "It is recommended to enable this option."));

    prpw->pwRotate = gtk_check_button_new_with_label(_("Use quasi-random dice"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), prpw->pwRotate, 0, 1, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(prpw->pwRotate, 2);
    gtk_widget_set_margin_end(prpw->pwRotate, 2);
#else
    gtk_widget_set_margin_left(prpw->pwRotate, 2);
    gtk_widget_set_margin_right(prpw->pwRotate, 2);
#endif
    gtk_widget_set_margin_top(prpw->pwRotate, 2);
    gtk_widget_set_margin_bottom(prpw->pwRotate, 2);
#else
    gtk_table_attach(GTK_TABLE(pwTable), prpw->pwRotate, 0, 1, 1, 2, GTK_FILL, GTK_FILL, 2, 2);
#endif
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwRotate), prw->rcRollout.fRotate);
    gtk_widget_set_tooltip_text(prpw->pwRotate,
                                _("This option ensures that every possible roll appears once in each set of 36 trials. This is only moderately useful if variance reduction is used but important if it isn't. It is recommended to enable this option."));

    prpw->pwInitial = gtk_check_button_new_with_label(_("Rollout as initial position"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), prpw->pwInitial, 1, 1, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(prpw->pwInitial, 2);
    gtk_widget_set_margin_end(prpw->pwInitial, 2);
#else
    gtk_widget_set_margin_left(prpw->pwInitial, 2);
    gtk_widget_set_margin_right(prpw->pwInitial, 2);
#endif
    gtk_widget_set_margin_top(prpw->pwInitial, 2);
    gtk_widget_set_margin_bottom(prpw->pwInitial, 2);
#else
    gtk_table_attach(GTK_TABLE(pwTable), prpw->pwInitial, 1, 2, 1, 2, GTK_FILL, GTK_FILL, 2, 2);
#endif
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(prpw->pwInitial), prw->rcRollout.fInitial);
    gtk_widget_set_tooltip_text(prpw->pwInitial,
                                _("This option ensures that the first ply roll is not a doublet."));

    return pwPage;
}

static void
gtk_save_rollout_settings(void)
{
    char *filename;
    char *folder;
    FILE *pf;
    folder = g_build_filename(szHomeDirectory, "rol", NULL);
    if (!g_file_test(folder, G_FILE_TEST_IS_DIR)) {
        g_mkdir(folder, 0700);
        if (!g_file_test(folder, G_FILE_TEST_IS_DIR)) {
            outputerrf(_("Failed to create %s"), folder);
            return;
        }
    }
    filename =
        GTKFileSelect(_("Save Rollout Settings As (*.rol)"), "*.rol", folder, NULL, GTK_FILE_CHOOSER_ACTION_SAVE);
    if (!filename)
        return;

    if (!g_str_has_suffix(filename, ".rol")) {
        char *tmp = g_strdup(filename);
        g_free(filename);
        filename = g_strconcat(tmp, ".rol", NULL);
        g_free(tmp);
    }

    errno = 0;
    pf = g_fopen(filename, "w");
    if (!pf) {
        outputerr(filename);
        g_free(filename);
        return;
    }
    SaveRolloutSettings(pf, "set rollout", &rcRollout);
    if (fclose(pf) == 0)
        errno = 0;
    if (errno)
        outputerr(filename);
    g_free(filename);
    return;
}

static void
gtk_load_rollout_settings(void)
{
    gchar *folder = g_build_filename(szHomeDirectory, "rol", NULL);
    gchar *filename =
        GTKFileSelect(_("Open rollout settings (*.rol)"), "*.rol", folder, NULL, GTK_FILE_CHOOSER_ACTION_OPEN);

    if (filename) {
        gchar *command = g_strconcat("load commands \"", filename, "\"", NULL);
        outputoff();
        UserCommand(command);
        outputon();
        g_free(command);
        g_free(filename);
    }
}


extern void
SetRollouts(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pwIgnore))
{
    int fOK = FALSE;
    int saveAs = TRUE;
    int loadRS = TRUE;
    rolloutwidget rw;
    rolloutpagegeneral RPGeneral;
    rolloutpagewidget RPPlayer0, RPPlayer1, RPPlayer0Late, RPPlayer1Late, RPTrunc;
    char sz[256];
    int i;
    const float epsilon = 1.0e-6f;

    while (saveAs || loadRS) {
        GtkWidget *pwDialog, *pwVBox;
#if GTK_CHECK_VERSION(3,0,0)
        GtkWidget *pwGrid;
        GtkWidget *pw;
#else
        GtkWidget *pwTable;
#endif
        GtkWidget *saveAsButton, *loadRSButton;

        memcpy(&rw.rcRollout, &rcRollout, sizeof(rcRollout));
        rw.prwGeneral = &RPGeneral;
        rw.prpwPages[0] = &RPPlayer0;
        rw.prpwPages[1] = &RPPlayer1;
        rw.prpwPages[2] = &RPPlayer0Late;
        rw.prpwPages[3] = &RPPlayer1Late;
        rw.prpwTrunc = &RPTrunc;
        rw.fCubeEqualChequer = fCubeEqualChequer;
        rw.fPlayersAreSame = fPlayersAreSame;
        rw.fTruncEqualPlayer0 = fTruncEqualPlayer0;
        rw.pfOK = &fOK;
        rw.psaveAs = &saveAs;
        rw.ploadRS = &loadRS;

        RPPlayer0.precCube = &rw.rcRollout.aecCube[0];
        RPPlayer0.precCheq = &rw.rcRollout.aecChequer[0];
        RPPlayer0.pmf = (movefilter *) rw.rcRollout.aaamfChequer[0];

        RPPlayer0Late.precCube = &rw.rcRollout.aecCubeLate[0];
        RPPlayer0Late.precCheq = &rw.rcRollout.aecChequerLate[0];
        RPPlayer0Late.pmf = (movefilter *) rw.rcRollout.aaamfLate[0];

        RPPlayer1.precCube = &rw.rcRollout.aecCube[1];
        RPPlayer1.precCheq = &rw.rcRollout.aecChequer[1];
        RPPlayer1.pmf = (movefilter *) rw.rcRollout.aaamfChequer[1];

        RPPlayer1Late.precCube = &rw.rcRollout.aecCubeLate[1];
        RPPlayer1Late.precCheq = &rw.rcRollout.aecChequerLate[1];
        RPPlayer1Late.pmf = (movefilter *) rw.rcRollout.aaamfLate[1];

        RPTrunc.precCube = &rw.rcRollout.aecCubeTrunc;
        RPTrunc.precCheq = &rw.rcRollout.aecChequerTrunc;

        saveAs = FALSE;
        loadRS = FALSE;
        pwDialog = GTKCreateDialog(_("SHARK - Rollouts"), DT_QUESTION,
                                   NULL, DIALOG_FLAG_MODAL, G_CALLBACK(SetRolloutsOK), &rw);

        saveAsButton = gtk_dialog_add_button(
            GTK_DIALOG(pwDialog), _("Save As"), 1);
        g_signal_connect(saveAsButton, "clicked", G_CALLBACK(save_rollout_as_clicked), &rw);

        loadRSButton = gtk_dialog_add_button(
            GTK_DIALOG(pwDialog), _("Load"), 2);
        g_signal_connect(loadRSButton, "clicked", G_CALLBACK(load_rs_clicked), &rw);

        gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), rw.RolloutNotebook = gtk_notebook_new());
        gtk_container_set_border_width(GTK_CONTAINER(rw.RolloutNotebook), 4);


        gtk_notebook_append_page(GTK_NOTEBOOK(rw.RolloutNotebook),
                                 RolloutPageGeneral(rw.prwGeneral, &rw), gtk_label_new(_("General Settings")));

#if GTK_CHECK_VERSION(3,0,0)
        pwVBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
        pwVBox = gtk_vbox_new(FALSE, 0);
#endif
        gtk_notebook_append_page(GTK_NOTEBOOK(rw.RolloutNotebook), pwVBox, gtk_label_new(_("Play Settings")));

#if GTK_CHECK_VERSION(3,0,0)
        pwGrid = gtk_grid_new();
        box_append_compat(GTK_BOX(pwVBox), pwGrid, FALSE, FALSE, 0);
#else
        pwTable = gtk_table_new(3, 2, FALSE);
        box_append_compat(GTK_BOX(pwVBox), pwTable, FALSE, FALSE, 0);
#endif

        rw.analysisDetails[0] = RolloutPage(rw.prpwPages[0], _("First Play (0) "), TRUE, &rw.frame[0]);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_widget_get_parent(rw.analysisDetails[0]->pwSettingWidgets), 0, 0, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
        gtk_widget_set_margin_start(pw, 4);
        gtk_widget_set_margin_end(pw, 4);
#else
        gtk_widget_set_margin_left(pw, 4);
        gtk_widget_set_margin_right(pw, 4);
#endif
        gtk_widget_set_margin_top(pw, 4);
        gtk_widget_set_margin_bottom(pw, 4);
#else
        gtk_table_attach(GTK_TABLE(pwTable), gtk_widget_get_parent(rw.analysisDetails[0]->pwSettingWidgets), 0, 1, 0, 1,
                         (GtkAttachOptions) 0, (GtkAttachOptions) 0, 4, 4);
#endif

        rw.analysisDetails[1] = RolloutPage(rw.prpwPages[1], _("First Play (1) "), TRUE, NULL);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_widget_get_parent(rw.analysisDetails[1]->pwSettingWidgets), 1, 0, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
        gtk_widget_set_margin_start(pw, 4);
        gtk_widget_set_margin_end(pw, 4);
#else
        gtk_widget_set_margin_left(pw, 4);
        gtk_widget_set_margin_right(pw, 4);
#endif
        gtk_widget_set_margin_top(pw, 4);
        gtk_widget_set_margin_bottom(pw, 4);
#else
        gtk_table_attach(GTK_TABLE(pwTable), gtk_widget_get_parent(rw.analysisDetails[1]->pwSettingWidgets), 1, 2, 0, 1,
                         (GtkAttachOptions) 0, (GtkAttachOptions) 0, 4, 4);
#endif

        rw.analysisDetails[2] = RolloutPage(rw.prpwPages[2], _("Later Play (0) "), TRUE, &rw.frame[1]);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_widget_get_parent(rw.analysisDetails[2]->pwSettingWidgets), 0, 1, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
        gtk_widget_set_margin_start(pw, 4);
        gtk_widget_set_margin_end(pw, 4);
#else
        gtk_widget_set_margin_left(pw, 4);
        gtk_widget_set_margin_right(pw, 4);
#endif
        gtk_widget_set_margin_top(pw, 4);
        gtk_widget_set_margin_bottom(pw, 4);
#else
        gtk_table_attach(GTK_TABLE(pwTable), gtk_widget_get_parent(rw.analysisDetails[2]->pwSettingWidgets), 0, 1, 1, 2,
                         (GtkAttachOptions) 0, (GtkAttachOptions) 0, 4, 4);
#endif

        rw.analysisDetails[3] = RolloutPage(rw.prpwPages[3], _("Later Play (1) "), TRUE, NULL);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_widget_get_parent(rw.analysisDetails[3]->pwSettingWidgets), 1, 1, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
        gtk_widget_set_margin_start(pw, 4);
        gtk_widget_set_margin_end(pw, 4);
#else
        gtk_widget_set_margin_left(pw, 4);
        gtk_widget_set_margin_right(pw, 4);
#endif
        gtk_widget_set_margin_top(pw, 4);
        gtk_widget_set_margin_bottom(pw, 4);
#else
        gtk_table_attach(GTK_TABLE(pwTable), gtk_widget_get_parent(rw.analysisDetails[3]->pwSettingWidgets), 1, 2, 1, 2,
                         (GtkAttachOptions) 0, (GtkAttachOptions) 0, 4, 4);
#endif

        rw.prpwTrunc->pmf = NULL;
        rw.analysisDetails[4] = RolloutPage(rw.prpwTrunc, _("Eval. at Truncation Point"), FALSE, NULL);
#if GTK_CHECK_VERSION(3,0,0)
        gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_widget_get_parent(rw.analysisDetails[4]->pwSettingWidgets), 0, 2, 1, 1);
#if GTK_CHECK_VERSION(3,12,0)
        gtk_widget_set_margin_start(pw, 4);
        gtk_widget_set_margin_end(pw, 4);
#else
        gtk_widget_set_margin_left(pw, 4);
        gtk_widget_set_margin_right(pw, 4);
#endif
        gtk_widget_set_margin_top(pw, 4);
        gtk_widget_set_margin_bottom(pw, 4);
#else
        gtk_table_attach(GTK_TABLE(pwTable), gtk_widget_get_parent(rw.analysisDetails[4]->pwSettingWidgets), 0, 1, 2, 3,
                         (GtkAttachOptions) 0, (GtkAttachOptions) 0, 4, 4);
#endif

        RPGeneral.pwPlayersAreSame = gtk_check_button_new_with_label(_("Use same settings for both players"));
        box_append_compat(GTK_BOX(pwVBox), RPGeneral.pwPlayersAreSame, FALSE, FALSE, 0);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(RPGeneral.pwPlayersAreSame), rw.fPlayersAreSame);
        g_signal_connect(G_OBJECT(RPGeneral.pwPlayersAreSame), "toggled", G_CALLBACK(PlayersSameToggled), &rw);

        RPGeneral.pwCubeEqualChequer =
            gtk_check_button_new_with_label(_("Cube decisions use same settings as checker play"));
        box_append_compat(GTK_BOX(pwVBox), RPGeneral.pwCubeEqualChequer, FALSE, FALSE, 0);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(RPGeneral.pwCubeEqualChequer), rw.fCubeEqualChequer);
        g_signal_connect(G_OBJECT(RPGeneral.pwCubeEqualChequer), "toggled", G_CALLBACK(CubeEqCheqToggled), &rw);

        RPGeneral.pwTruncEqualPlayer0 = gtk_check_button_new_with_label(_("Use player 0 setting for truncation point"));
        box_append_compat(GTK_BOX(pwVBox), RPGeneral.pwTruncEqualPlayer0, FALSE, FALSE, 0);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(RPGeneral.pwTruncEqualPlayer0), rw.fTruncEqualPlayer0);
        g_signal_connect(G_OBJECT(RPGeneral.pwTruncEqualPlayer0), "toggled", G_CALLBACK(TruncEqualPlayer0Toggled), &rw);

        /* Set things up correctly */
        LateEvalToggled(NULL, &rw);
        STDStopToggled(NULL, &rw);
        JsdStopToggled(NULL, &rw);
        TruncEnableToggled(NULL, &rw);
        CubeEqCheqToggled(NULL, &rw);
        PlayersSameToggled(NULL, &rw);
        CubefulToggled(NULL, &rw);

        GTKRunDialog(pwDialog);

        for (i = 0; i < 5; i++)
            free(rw.analysisDetails[i]);

        if (fOK || saveAs) {
            unsigned int fCubeful;
            outputoff();

            if ((fCubeful = rw.rcRollout.fCubeful) != rcRollout.fCubeful) {
                sprintf(sz, "set rollout cubeful %s", fCubeful ? "on" : "off");
                UserCommand(sz);

                for (i = 0; i < 2; ++i) {
                    /* replicate main page cubeful on/of in all evals */
                    rw.rcRollout.aecChequer[i].fCubeful = fCubeful;
                    rw.rcRollout.aecChequerLate[i].fCubeful = fCubeful;
                    rw.rcRollout.aecCube[i].fCubeful = fCubeful;
                    rw.rcRollout.aecCubeLate[i].fCubeful = fCubeful;
                }
                rw.rcRollout.aecCubeTrunc.fCubeful = rw.rcRollout.aecChequerTrunc.fCubeful = fCubeful;

            }

            for (i = 0; i < 2; ++i) {


                if (EvalCmp(&rw.rcRollout.aecCube[i], &rcRollout.aecCube[i], 1)) {
                    sprintf(sz, "set rollout player %d cubedecision", i);
                    SetEvalCommands(sz, &rw.rcRollout.aecCube[i], &rcRollout.aecCube[i]);
                }
                if (EvalCmp(&rw.rcRollout.aecChequer[i], &rcRollout.aecChequer[i], 1)) {
                    sprintf(sz, "set rollout player %d chequer", i);
                    SetEvalCommands(sz, &rw.rcRollout.aecChequer[i], &rcRollout.aecChequer[i]);
                }

                sprintf(sz, "set rollout player %d movefilter", i);
                SetMovefilterCommands(sz, rw.rcRollout.aaamfChequer[i], rcRollout.aaamfChequer[i]);

                if (EvalCmp(&rw.rcRollout.aecCubeLate[i], &rcRollout.aecCubeLate[i], 1)) {
                    sprintf(sz, "set rollout late player %d cube", i);
                    SetEvalCommands(sz, &rw.rcRollout.aecCubeLate[i], &rcRollout.aecCubeLate[i]);
                }

                if (EvalCmp(&rw.rcRollout.aecChequerLate[i], &rcRollout.aecChequerLate[i], 1)) {
                    sprintf(sz, "set rollout late player %d chequer", i);
                    SetEvalCommands(sz, &rw.rcRollout.aecChequerLate[i], &rcRollout.aecChequerLate[i]);
                }

                sprintf(sz, "set rollout late player %d movefilter", i);
                SetMovefilterCommands(sz, rw.rcRollout.aaamfLate[i], rcRollout.aaamfLate[i]);

            }

            if (EvalCmp(&rw.rcRollout.aecCubeTrunc, &rcRollout.aecCubeTrunc, 1)) {
                SetEvalCommands("set rollout truncation cube", &rw.rcRollout.aecCubeTrunc, &rcRollout.aecCubeTrunc);
            }

            if (EvalCmp(&rw.rcRollout.aecChequerTrunc, &rcRollout.aecChequerTrunc, 1)) {
                SetEvalCommands("set rollout truncation chequer",
                                &rw.rcRollout.aecChequerTrunc, &rcRollout.aecChequerTrunc);
            }

            if (rw.rcRollout.fCubeful != rcRollout.fCubeful) {
                sprintf(sz, "set rollout cubeful %s", rw.rcRollout.fCubeful ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.fVarRedn != rcRollout.fVarRedn) {
                sprintf(sz, "set rollout varredn %s", rw.rcRollout.fVarRedn ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.fInitial != rcRollout.fInitial) {
                sprintf(sz, "set rollout initial %s", rw.rcRollout.fInitial ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.fRotate != rcRollout.fRotate) {
                sprintf(sz, "set rollout quasirandom %s", rw.rcRollout.fRotate ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.fLateEvals != rcRollout.fLateEvals) {
                sprintf(sz, "set rollout late enable %s", rw.rcRollout.fLateEvals ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.fDoTruncate != rcRollout.fDoTruncate) {
                sprintf(sz, "set rollout truncation enable %s", rw.rcRollout.fDoTruncate ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.nTruncate != rcRollout.nTruncate) {
                sprintf(sz, "set rollout truncation plies %u", rw.rcRollout.nTruncate);
                UserCommand(sz);
            }

            if (rw.rcRollout.nTrials != rcRollout.nTrials) {
                sprintf(sz, "set rollout trials %u", rw.rcRollout.nTrials);
                UserCommand(sz);
            }

            if (rw.rcRollout.fStopOnSTD != rcRollout.fStopOnSTD) {
                sprintf(sz, "set rollout limit enable %s", rw.rcRollout.fStopOnSTD ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.nMinimumGames != rcRollout.nMinimumGames) {
                sprintf(sz, "set rollout limit minimumgames %u", rw.rcRollout.nMinimumGames);
                UserCommand(sz);
            }

            if (fabsf(rw.rcRollout.rStdLimit - rcRollout.rStdLimit) > epsilon) {
                gchar buf[G_ASCII_DTOSTR_BUF_SIZE];
                sprintf(sz, "set rollout limit maxerr %s",
                        g_ascii_formatd(buf, G_ASCII_DTOSTR_BUF_SIZE, "%5.4f", rw.rcRollout.rStdLimit));
                UserCommand(sz);
            }

            /* ======================= */

            if (rw.rcRollout.fStopOnJsd != rcRollout.fStopOnJsd) {
                sprintf(sz, "set rollout jsd stop %s", rw.rcRollout.fStopOnJsd ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.nMinimumJsdGames != rcRollout.nMinimumJsdGames) {
                sprintf(sz, "set rollout jsd minimumgames %u", rw.rcRollout.nMinimumJsdGames);
                UserCommand(sz);
            }

            if (fabsf(rw.rcRollout.rJsdLimit - rcRollout.rJsdLimit) > epsilon) {
                gchar buf[G_ASCII_DTOSTR_BUF_SIZE];
                sprintf(sz, "set rollout jsd limit %s",
                        g_ascii_formatd(buf, G_ASCII_DTOSTR_BUF_SIZE, "%5.4f", rw.rcRollout.rJsdLimit));
                UserCommand(sz);
            }


            if (rw.rcRollout.nLate != rcRollout.nLate) {
                sprintf(sz, "set rollout late plies %u", rw.rcRollout.nLate);
                UserCommand(sz);
            }

            if (rw.rcRollout.nSeed != rcRollout.nSeed) {
                sprintf(sz, "set rollout seed %lu", rw.rcRollout.nSeed);
                UserCommand(sz);
            }

            if (rw.rcRollout.fTruncBearoff2 != rcRollout.fTruncBearoff2) {
                sprintf(sz, "set rollout bearofftruncation exact %s", rw.rcRollout.fTruncBearoff2 ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.rcRollout.fTruncBearoffOS != rcRollout.fTruncBearoffOS) {
                sprintf(sz, "set rollout bearofftruncation onesided %s", rw.rcRollout.fTruncBearoffOS ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.fCubeEqualChequer != fCubeEqualChequer) {
                sprintf(sz, "set rollout cube-equal-chequer %s", rw.fCubeEqualChequer ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.fPlayersAreSame != fPlayersAreSame) {
                sprintf(sz, "set rollout players-are-same %s", rw.fPlayersAreSame ? "on" : "off");
                UserCommand(sz);
            }

            if (rw.fTruncEqualPlayer0 != fTruncEqualPlayer0) {
                sprintf(sz, "set rollout truncate-equal-player0 %s", rw.fTruncEqualPlayer0 ? "on" : "off");
                UserCommand(sz);
            }

            UserCommand("save settings");
            outputon();
            if (saveAs)
                gtk_save_rollout_settings();
            else if (fOK)
                break;
        }
        if (loadRS)
            gtk_load_rollout_settings();
    }
}

void
GTKTextWindow(const char *szOutput, const char *title, const dialogtype type, GtkWidget * parent)
{

    GtkWidget *pwDialog = GTKCreateDialog(title, type, parent, 0, NULL, NULL);
    GtkWidget *pwText;
    GtkWidget *sw;
    GtkWidget *notice;
    GtkWidget *pwh, *pwv;
    GtkTextBuffer *buffer;
    GtkTextIter iter;
    GtkRequisition req;
    gchar *sz;

    GtkClipboard* clipboard = gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
    gtk_clipboard_set_text(clipboard, szOutput, -1);

    pwText = gtk_text_view_new();
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(pwText), GTK_WRAP_NONE);
    gtk_text_view_set_editable(GTK_TEXT_VIEW(pwText), FALSE);

    buffer = gtk_text_buffer_new(NULL);
    gtk_text_buffer_create_tag(buffer, "monospace", "family", "monospace", NULL);
    gtk_text_buffer_get_end_iter(buffer, &iter);
    gtk_text_buffer_insert_with_tags_by_name(buffer, &iter, szOutput, -1, "monospace", NULL);
    gtk_text_view_set_buffer(GTK_TEXT_VIEW(pwText), buffer);

#if GTK_CHECK_VERSION(4,0,0)
    sw = gtk_scrolled_window_new();
#else
    sw = gtk_scrolled_window_new(NULL, NULL);
#endif
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(sw), pwText);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_get_preferred_size(GTK_WIDGET(pwText), &req, NULL);
#else
    gtk_widget_size_request(GTK_WIDGET(pwText), &req);
#endif

    sz = g_strdup_printf(_("%s copied to clipboard"), title);
    notice = gtk_label_new(sz);
    g_free(sz);

#if GTK_CHECK_VERSION(3,0,0)
    pwh = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    pwv = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwh = gtk_hbox_new(FALSE, 0);
    pwv = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwh), pwv, TRUE, TRUE, 0);

    box_append_compat(GTK_BOX(pwv), sw, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(pwv), notice, FALSE, FALSE, 0);

    gtk_window_set_default_size(GTK_WINDOW(pwDialog), -1, MIN(500, req.height + 200));

    box_append_compat(GTK_BOX(DialogArea(pwDialog, DA_MAIN)), pwh, TRUE, TRUE, 0);

    gtk_window_set_modal(GTK_WINDOW(pwDialog), TRUE);
    gtk_window_set_transient_for(GTK_WINDOW(pwDialog), GTK_WINDOW(pwMain));
    g_signal_connect(G_OBJECT(pwDialog), "destroy", G_CALLBACK(gtk_main_quit), NULL);

    GTKRunDialog(pwDialog);
}

extern void
GTKEval(char *szOutput)
{
    GTKTextWindow(szOutput, _("SHARK - Evaluation"), DT_INFO, NULL);
}

static void
DestroyHint(gpointer p, GObject * UNUSED(obj))
{

    movelist *pml = p;

    if (pml) {
        if (pml->amMoves)
            g_free(pml->amMoves);

        g_free(pml);
    }

    SetPanelWidget(WINDOW_HINT, NULL);
}

static void
HintOK(GtkWidget * UNUSED(pw), void *UNUSED(unused))
{
    getWindowGeometry(WINDOW_HINT);
    DestroyPanel(WINDOW_HINT);
}

extern void
GTKCubeHint(moverecord * pmr, const matchstate * pms, int did_double, int did_take, int hist)
{

    GtkWidget *pw, *pwHint, *da;

    if (GetPanelWidget(WINDOW_HINT))
        gtk_widget_destroy(GetPanelWidget(WINDOW_HINT));

    pwHint = GTKCreateDialog(_("SHARK - Hint"), DT_INFO, NULL, DIALOG_FLAG_NOTIDY, G_CALLBACK(HintOK), NULL);
    SetPanelWidget(WINDOW_HINT, pwHint);

    pw = CreateCubeAnalysis(pmr, pms, did_double, did_take, hist);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwHint, DA_MAIN)), pw);

    da = DialogArea(pwHint, DA_OK);
    if (da != NULL)
        gtk_widget_grab_focus(da);

    setWindowGeometry(WINDOW_HINT);
    g_object_weak_ref(G_OBJECT(pwHint), DestroyHint, NULL);

    gtk_window_set_default_size(GTK_WINDOW(pwHint), 400, 300);

    gtk_widget_show_all(pwHint);
}

/*
 * Give hints for resignation
 *
 * Input:
 *    rEqBefore: equity before resignation
 *    rEqAfter: equity after resignation
 *    pci: cubeinfo
 *    fOUtputMWC: output in MWC or equity
 *
 * FIXME: Include arOutput in the dialog, so the the user
 *        can see how many gammons/backgammons she'll win.
 * FIXME: This only handles the acceptance / refusal side.
 *        Comment on the resignation itself as well.
 */

extern void
GTKResignHint(float UNUSED(arOutput[]), float rEqBefore, float rEqAfter, cubeinfo * pci, int fMWC)
{
    GtkWidget *pwDialog = GTKCreateDialog(_("SHARK - Hint"), DT_INFO,
                                          NULL, DIALOG_FLAG_MODAL, NULL, NULL);
    GtkWidget *pw;
#if GTK_CHECK_VERSION(3,0,0)
    GtkWidget *pwGrid;
#else
    GtkWidget *pwTable;
#endif
    char *pch, sz[16];

#if GTK_CHECK_VERSION(3,0,0)
    pwGrid = gtk_grid_new();
#else
    pwTable = gtk_table_new(2, 3, FALSE);
#endif

    /* equity before resignation */

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid),  pw =
                     gtk_label_new(fMWC ? _("MWC before resignation") : _("Equity before resignation")), 0, 0, 1, 1);
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_widget_set_vexpand(pw, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pw, 4);
    gtk_widget_set_margin_end(pw, 4);
#else
    gtk_widget_set_margin_left(pw, 4);
    gtk_widget_set_margin_right(pw, 4);
#endif
    gtk_widget_set_halign(pw, GTK_ALIGN_START);
    gtk_widget_set_valign(pw, GTK_ALIGN_CENTER);
#else
    gtk_table_attach(GTK_TABLE(pwTable), pw =
                     gtk_label_new(fMWC ? _("MWC before resignation") : _("Equity before resignation")), 0, 1, 0, 1,
                     GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 4, 0);
    gtk_misc_set_alignment(GTK_MISC(pw), 0.0, 0.5);
#endif

    if (fMWC)
        sprintf(sz, "%6.2f%%", 100.0f * (eq2mwc(-rEqBefore, pci)));
    else
        sprintf(sz, "%+6.3f", -rEqBefore);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_label_new(sz), 1, 0, 1, 1);
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_widget_set_vexpand(pw, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pw, 4);
    gtk_widget_set_margin_end(pw, 4);
#else
    gtk_widget_set_margin_left(pw, 4);
    gtk_widget_set_margin_right(pw, 4);
#endif
    gtk_widget_set_halign(pw, GTK_ALIGN_END);
    gtk_widget_set_valign(pw, GTK_ALIGN_CENTER);
#else
    gtk_table_attach(GTK_TABLE(pwTable), pw = gtk_label_new(sz),
                     1, 2, 0, 1, GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 4, 0);
    gtk_misc_set_alignment(GTK_MISC(pw), 1.0, 0.5);
#endif

    /* equity after resignation */

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid),  pw =
                     gtk_label_new(fMWC ? _("MWC after resignation") : _("Equity after resignation")), 0, 1, 1, 1);
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_widget_set_vexpand(pw, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pw, 4);
    gtk_widget_set_margin_end(pw, 4);
#else
    gtk_widget_set_margin_left(pw, 4);
    gtk_widget_set_margin_right(pw, 4);
#endif
    gtk_widget_set_halign(pw, GTK_ALIGN_START);
    gtk_widget_set_valign(pw, GTK_ALIGN_CENTER);
#else
    gtk_table_attach(GTK_TABLE(pwTable), pw =
                     gtk_label_new(fMWC ? _("MWC after resignation") : _("Equity after resignation")), 0, 1, 1, 2,
                     GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 4, 0);
    gtk_misc_set_alignment(GTK_MISC(pw), 0.0, 0.5);
#endif

    if (fMWC)
        sprintf(sz, "%6.2f%%", 100.0f * eq2mwc(-rEqAfter, pci));
    else
        sprintf(sz, "%+6.3f", -rEqAfter);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_label_new(sz), 1, 1, 1, 1);
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_widget_set_vexpand(pw, TRUE);
#if GTK_CHECK_VERSION(3,12,0)
    gtk_widget_set_margin_start(pw, 4);
    gtk_widget_set_margin_end(pw, 4);
#else
    gtk_widget_set_margin_left(pw, 4);
    gtk_widget_set_margin_right(pw, 4);
#endif
    gtk_widget_set_halign(pw, GTK_ALIGN_END);
    gtk_widget_set_valign(pw, GTK_ALIGN_CENTER);
#else
    gtk_table_attach(GTK_TABLE(pwTable), pw = gtk_label_new(sz),
                     1, 2, 1, 2, GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 4, 0);
    gtk_misc_set_alignment(GTK_MISC(pw), 1.0, 0.5);
#endif

    if (-rEqAfter >= -rEqBefore)
        pch = _("You should accept the resignation!");
    else
        pch = _("You should reject the resignation!");

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwGrid), pw = gtk_label_new(pch), 0, 2, 2, 1);
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_widget_set_vexpand(pw, TRUE);
    gtk_widget_set_margin_top(pw, 8);
    gtk_widget_set_margin_bottom(pw, 8);

    gtk_container_set_border_width(GTK_CONTAINER(pwGrid), 8);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwGrid);
#else
    gtk_table_attach(GTK_TABLE(pwTable), gtk_label_new(pch),
                     0, 2, 2, 3, GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 8);

    gtk_container_set_border_width(GTK_CONTAINER(pwTable), 8);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwTable);
#endif

    GTKRunDialog(pwDialog);
}

extern void
GTKHint(moverecord * pmr, int hist)
{
    GtkWidget *pwMoves, *pwHint;
    if (!pmr || pmr->ml.cMoves < 1) {
        outputerrf(_("There are no legal moves. Figure it out yourself."));
        return;
    }

    if (GetPanelWidget(WINDOW_HINT))
        gtk_widget_destroy(GetPanelWidget(WINDOW_HINT));

    pwMoves = CreateMoveList(pmr, TRUE, TRUE, TRUE, hist);

    /* create dialog */

    pwHint = GTKCreateDialog(_("SHARK - Hint"), DT_INFO, NULL, DIALOG_FLAG_NONE, G_CALLBACK(HintOK), NULL);
    SetPanelWidget(WINDOW_HINT, pwHint);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwHint, DA_MAIN)), pwMoves);

    setWindowGeometry(WINDOW_HINT);
    g_object_weak_ref(G_OBJECT(pwHint), DestroyHint, NULL);

    if (!IsPanelDocked(WINDOW_HINT))
        gtk_window_set_default_size(GTK_WINDOW(pwHint), fGUIDeveloper ? 400 : 560, fGUIDeveloper ? 300 : -1);

    gtk_widget_show_all(pwHint);
}

static void
SetMouseCursor(GdkCursorType cursorType)
{
    if (!GDK_IS_WINDOW(gtk_widget_get_window(pwMain))) {
        g_assert_not_reached();
        return;
    }
    if (cursorType) {
        GdkCursor *cursor;

        cursor = gdk_cursor_new_for_display(gtk_widget_get_display(pwMain), cursorType);
        gdk_window_set_cursor(gtk_widget_get_window(pwMain), cursor);
#if GTK_CHECK_VERSION(3,0,0)
        g_object_unref(cursor);
#else
        gdk_cursor_unref(cursor);
#endif
    } else
        gdk_window_set_cursor(gtk_widget_get_window(pwMain), NULL);
}

extern void
GTKProgressStart(const char *sz)
{
    GTKSuspendInput();

    if (sz)
        gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idProgress, sz);

    SetMouseCursor(GDK_WATCH);
}

extern void
GTKProgressStartValue(char *sz, int UNUSED(iMax))
{
    GTKSuspendInput();

    if (sz)
        gtk_statusbar_push(GTK_STATUSBAR(pwStatus), idProgress, sz);

    SetMouseCursor(GDK_WATCH);
}

extern void
GTKProgressValue(int iValue, int iMax)
{
    gchar *gsz;
    gdouble frac = 1.0 * iValue / (1.0 * iMax);
    gsz = g_strdup_printf("%d/%d (%.0f%%)", iValue, iMax, 100 * frac);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(pwProgress), gsz);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pwProgress), frac);
    g_free(gsz);

    ProcessEvents();
}

extern void
GTKProgress(void)
{
    gtk_progress_bar_pulse(GTK_PROGRESS_BAR(pwProgress));

    ProcessEvents();
}

extern void
GTKProgressEnd(void)
{
    GTKResumeInput();

    if (!pwProgress)            /*safe guard on language change */
        return;

    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pwProgress), 0.0);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(pwProgress), " ");
    gtk_statusbar_pop(GTK_STATUSBAR(pwStatus), idProgress);

    SetMouseCursor(GDK_X_CURSOR);
}

extern void
GTKShowScoreSheet(void)
{
    GtkWidget *pwDialog, *pwBox;
    GtkWidget *hbox;
    GtkWidget *view;
    GtkWidget *pwScrolled;
    GtkCellRenderer *renderer;
    GtkTreeViewColumn *column;
    GtkListStore *store;
    char title[100];
    listOLD *pl;

    sprintf(title, "%s - ", _("Score Sheet"));
    if (ms.nMatchTo > 0)
        sprintf(title + strlen(title), ngettext("%d point match", "%d points match", ms.nMatchTo), ms.nMatchTo);
    else
        strcat(title, _("Money Session"));

    pwDialog = GTKCreateDialog(title, DT_INFO, NULL, DIALOG_FLAG_MODAL, NULL, NULL);
#if GTK_CHECK_VERSION(3,0,0)
    pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwBox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwBox), 8);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwBox);

    gtk_container_set_border_width(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), 4);

#if GTK_CHECK_VERSION(3,0,0)
    hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    hbox = gtk_hbox_new(FALSE, 0);
#endif
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), hbox);

    store = gtk_list_store_new(2, G_TYPE_INT, G_TYPE_INT);

    for (pl = lMatch.plNext; pl->p; pl = pl->plNext) {
        int score[2];
        GtkTreeIter iter;
        listOLD *plg = pl->plNext->p;

        if (plg) {
            moverecord *pmr = plg->plNext->p;
            score[0] = pmr->g.anScore[0];
            score[1] = pmr->g.anScore[1];
        } else {
            moverecord *pmr;

            plg = pl->p;
            if (!plg)
                continue;

            pmr = plg->plNext->p;
            score[0] = pmr->g.anScore[0];
            score[1] = pmr->g.anScore[1];
            if (pmr->g.fWinner == -1) {
                if (pl == lMatch.plNext) {      /* First game */
                    score[0] = score[1] = 0;
                } else
                    continue;
            } else {
                score[pmr->g.fWinner] += pmr->g.nPoints;
                if (ms.nMatchTo && score[pmr->g.fWinner] > ms.nMatchTo)
                    score[pmr->g.fWinner] = ms.nMatchTo;
            }
        }
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, 0, score[0], 1, score[1], -1);
    }

    pwScrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwScrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    view = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(store);

    renderer = gtk_cell_renderer_text_new();
    column = gtk_tree_view_column_new_with_attributes(underscore_escape(ap[0].szName), renderer, "text", 0, NULL);
    gtk_tree_view_column_set_min_width(column, 75);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), column);

    renderer = gtk_cell_renderer_text_new();
    column = gtk_tree_view_column_new_with_attributes(underscore_escape(ap[1].szName), renderer, "text", 1, NULL);
    gtk_tree_view_column_set_min_width(column, 75);
    gtk_tree_view_append_column(GTK_TREE_VIEW(view), column);

    gtk_container_add(GTK_CONTAINER(pwScrolled), view);
    box_append_compat(GTK_BOX(hbox), pwScrolled, TRUE, TRUE, 0);

    GTKRunDialog(pwDialog);
}

/* Web addresses used by the About window. An empty string hides the matching button
 * (fill them in when the SHARK website and the public source repository exist). */
#define SHARK_SOURCE_URL "https://sharkgammon.com"
#define SHARK_SUPPORT_ADDRESS "support@sharkgammon.com"
#define SHARK_WEBSITE_URL "https://sharkgammon.com"
#define SHARK_FEEDBACK_ADDRESS "info@sharkgammon.com"

#define SHARK_COPYRIGHT_LINE "Copyright \302\251 2026 Caglar Ozturk"

static const char szSharkAboutText[] =
    "The SHARK program is open-source software based on GNU Backgammon, released under the GNU General "
    "Public License, version 3 or (at your option) any later version. You may use, study, change and "
    "share it under the terms of that license. SHARK is a modified version of GNU Backgammon.\n\n"
    "The SHARK name and logo, the bot portrait pictures and the other artwork are not covered by that "
    "license. All rights in them are reserved.\n\n"
    "The source code is available from the download page at https://sharkgammon.com\n\n"
    "This program comes with NO WARRANTY, to the extent permitted by law.";

static const char szSharkLicenseText[] =
    SHARK_COPYRIGHT_LINE "\n\n"
    "The SHARK program is open-source software based on GNU Backgammon. It is released under the GNU "
    "General Public License, version 3 or (at your option) any later version, the same license as GNU "
    "Backgammon. You may use, study, change and share it under the terms of that license. The full text "
    "of the license is on the "
    "\"GNU GPL\" tab.\n\n"
    "SHARK is built on the work of the GNU Backgammon authors and contributors, who keep their copyright "
    "in their work. See Credits.\n\n"
    "What the GNU license does not cover\n\n"
    "Some parts of SHARK are not licensed under the GNU license:\n"
    "  - the SHARK name and logo;\n"
    "  - the bot portrait pictures and other artwork.\n"
    "All rights in these are reserved by the copyright holder. You may not use them in other products "
    "without written permission.\n\n"
    "Programs that run alongside SHARK as separate programs may be distributed under their own terms.\n\n"
    "The source code of SHARK is available from the download page at https://sharkgammon.com\n\n"
    "No warranty\n\n"
    "SHARK comes with NO WARRANTY, to the extent permitted by law. See the \"Warranty\" tab.";

static GtkWidget *
LicensePage(const char *text)
{
    GtkWidget *sw = gtk_scrolled_window_new(NULL, NULL);
    GtkWidget *tv = gtk_text_view_new();

    gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(tv), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), 10);
    gtk_text_view_set_right_margin(GTK_TEXT_VIEW(tv), 10);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(tv), 8);
    gtk_text_buffer_set_text(gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv)), text, -1);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(sw), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(sw, 640, 420);
    gtk_container_add(GTK_CONTAINER(sw), tv);
    return sw;
}

static char *
JoinLines(char *psz[])
{
    GString *gst = g_string_new(NULL);

    while (*psz)
        g_string_append_printf(gst, "%s\n", *psz++);
    return g_string_free(gst, FALSE);
}

/* License window: three tabs (SHARK, GNU GPL, Warranty) */
static void
GtkShowLicense(GtkWidget * parent)
{
    GtkWidget *pwDialog, *nb;
    char *szCopying = JoinLines(aszCopying);
    char *szWarranty = JoinLines(aszWarranty);

    pwDialog = GTKCreateDialog(_("SHARK - License"), DT_INFO, parent, DIALOG_FLAG_MODAL, NULL, NULL);
    nb = gtk_notebook_new();
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), LicensePage(szSharkLicenseText), gtk_label_new(_("SHARK")));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), LicensePage(szCopying), gtk_label_new(_("GNU GPL")));
    gtk_notebook_append_page(GTK_NOTEBOOK(nb), LicensePage(szWarranty), gtk_label_new(_("Warranty")));
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), nb);
    g_free(szCopying);
    g_free(szWarranty);
    GTKRunDialog(pwDialog);
}

static void
GtkOpenSourceCode(GtkWidget * UNUSED(parent))
{
    OpenURL(SHARK_SOURCE_URL);
}

static void
GtkCopyAddress(GtkWidget * pwButton, gpointer UNUSED(unused))
{
    GtkWidget *pwEntry = g_object_get_data(G_OBJECT(pwButton), "address-entry");
    GtkWidget *pwHint = g_object_get_data(G_OBJECT(pwButton), "copied-hint");

    gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), gtk_entry_get_text(GTK_ENTRY(pwEntry)), -1);
    gtk_label_set_text(GTK_LABEL(pwHint), _("Copied"));
}

/* Small window showing an e-mail address the user can select and copy (no mail program is started). */
static void
GtkShowAddress(GtkWidget * parent, const char *title, const char *text, const char *address)
{
    GtkWidget *pwDialog, *pwBox, *pwRow, *pwEntry, *pwButton, *pwHint;

    pwDialog = GTKCreateDialog(title, DT_INFO, parent, DIALOG_FLAG_MODAL | DIALOG_FLAG_CLOSEBUTTON, NULL, NULL);
    pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    g_object_set(pwBox, "margin", 12, NULL);
    box_append_compat(GTK_BOX(pwBox), gtk_label_new(text), FALSE, FALSE, 0);

    pwRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    pwEntry = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(pwEntry), address);
    gtk_editable_set_editable(GTK_EDITABLE(pwEntry), FALSE);
    gtk_entry_set_width_chars(GTK_ENTRY(pwEntry), 30);
    pwButton = gtk_button_new_with_label(_("Copy address"));
    pwHint = gtk_label_new("");
    g_object_set_data(G_OBJECT(pwButton), "address-entry", pwEntry);
    g_object_set_data(G_OBJECT(pwButton), "copied-hint", pwHint);
    g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkCopyAddress), NULL);
    box_append_compat(GTK_BOX(pwRow), pwEntry, TRUE, TRUE, 0);
    box_append_compat(GTK_BOX(pwRow), pwButton, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwBox), pwRow, FALSE, FALSE, 0);
    box_append_compat(GTK_BOX(pwBox), pwHint, FALSE, FALSE, 0);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwBox);
    gtk_widget_grab_focus(pwEntry);     /* the address starts selected: Ctrl+C works at once */
    GTKRunDialog(pwDialog);
}

static void
GtkOpenSupport(GtkWidget * parent)
{
    GtkShowAddress(parent, _("Report a problem"), _("To report a problem, write to:"), SHARK_SUPPORT_ADDRESS);
}

static void
GtkOpenWebsite(GtkWidget * UNUSED(parent))
{
    OpenURL(SHARK_WEBSITE_URL);
}

static void
GtkOpenFeedback(GtkWidget * parent)
{
    GtkShowAddress(parent, _("Send feedback"), _("We welcome suggestions and feedback. Write to:"),
                   SHARK_FEEDBACK_ADDRESS);
}

static void
GtkShowEngine(GtkWidget * parent)
{
    char *szBuffer[2];
    szBuffer[0] = g_new0(char, 4096);
    szBuffer[1] = NULL;
    EvalStatus(szBuffer[0]);
    ShowList(szBuffer, _("Evaluation Engine"), parent);
    g_free(szBuffer[0]);
}

extern void
GTKShowVersion(void)
{
    GtkWidget *pwDialog, *pwButtonBox, *pwButton;
    GtkWidget *image;
    gchar *fn;

    pwDialog =
        GTKCreateDialog(_("About SHARK"), DT_CUSTOM, NULL, DIALOG_FLAG_MODAL | DIALOG_FLAG_CLOSEBUTTON, NULL,
                        NULL);
    gtk_window_set_resizable(GTK_WINDOW(pwDialog), FALSE);

    fn = g_build_filename(getPkgDataDir(), "pixmaps", "gnubg-big.png", NULL);
    image = gtk_image_new_from_file(fn);
    g_free(fn);
#if GTK_CHECK_VERSION(3,0,0)
    g_object_set(image, "margin", 8, NULL);
#else
    gtk_misc_set_padding(GTK_MISC(image), 8, 8);
#endif
    {
        /* picture with the copyright line and a short license note under it */
        GtkWidget *pwLeft = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
        GtkWidget *pwNote = gtk_label_new(SHARK_COPYRIGHT_LINE);
        GtkWidget *pwAbout = gtk_label_new(szSharkAboutText);

        gtk_label_set_line_wrap(GTK_LABEL(pwAbout), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(pwAbout), 48);
        gtk_label_set_justify(GTK_LABEL(pwAbout), GTK_JUSTIFY_LEFT);
        g_object_set(pwNote, "margin-left", 8, "margin-right", 8, NULL);
        g_object_set(pwAbout, "margin-left", 8, "margin-right", 8, "margin-bottom", 8, NULL);
        box_append_compat(GTK_BOX(pwLeft), image, FALSE, FALSE, 0);
        box_append_compat(GTK_BOX(pwLeft), pwNote, FALSE, FALSE, 4);
        box_append_compat(GTK_BOX(pwLeft), pwAbout, FALSE, FALSE, 4);
        box_append_compat(GTK_BOX(DialogArea(pwDialog, DA_MAIN)), pwLeft, FALSE, FALSE, 0);
    }

    /* Buttons on right side */
#if GTK_CHECK_VERSION(3,0,0)
    pwButtonBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwButtonBox = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(DialogArea(pwDialog, DA_MAIN)), pwButtonBox, FALSE, FALSE, 8);

    box_append_compat(GTK_BOX(pwButtonBox), pwButton = gtk_button_new_with_label(_("Credits")), FALSE, FALSE, 8);
    g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GTKCommandShowCredits), pwDialog);

    box_append_compat(GTK_BOX(pwButtonBox), pwButton = gtk_button_new_with_label(_("License")), FALSE, FALSE, 8);
    g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkShowLicense), pwDialog);

    if (SHARK_SOURCE_URL[0]) {
        box_append_compat(GTK_BOX(pwButtonBox),
                          pwButton = gtk_button_new_with_label(_("Source code")), FALSE, FALSE, 8);
        g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkOpenSourceCode), pwDialog);
    }

    box_append_compat(GTK_BOX(pwButtonBox), pwButton = gtk_button_new_with_label(_("Version info")), FALSE, FALSE, 8);
    g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GTKShowBuildInfo), pwDialog);

    {
        box_append_compat(GTK_BOX(pwButtonBox),
                          pwButton = gtk_button_new_with_label(_("Report a problem")), FALSE, FALSE, 8);
        g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkOpenSupport), pwDialog);
    }

    {
        box_append_compat(GTK_BOX(pwButtonBox),
                          pwButton = gtk_button_new_with_label(_("Send feedback")), FALSE, FALSE, 8);
        g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkOpenFeedback), pwDialog);
    }

    if (SHARK_WEBSITE_URL[0]) {
        box_append_compat(GTK_BOX(pwButtonBox),
                          pwButton = gtk_button_new_with_label(_("Website")), FALSE, FALSE, 8);
        g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkOpenWebsite), pwDialog);
    }

    /* developer mode only (not mentioned anywhere in the program) */
    if (fGUIDeveloper) {
        box_append_compat(GTK_BOX(pwButtonBox),
                          pwButton = gtk_button_new_with_label(_("Evaluation Engine")), FALSE, FALSE, 8);
        g_signal_connect(G_OBJECT(pwButton), "clicked", G_CALLBACK(GtkShowEngine), pwDialog);
    }
    GTKRunDialog(pwDialog);
}

static GtkWidget *
SelectableLabel(GtkWidget * UNUSED(reference), const char *text)
{
    GtkWidget *pwLabel = gtk_label_new(text);
    gtk_label_set_selectable(GTK_LABEL(pwLabel), TRUE);
    return pwLabel;
}

static void
CopyVersionInfo(GtkWidget * pw, gpointer UNUSED(p))
{
    const char *sz = g_object_get_data(G_OBJECT(pw), "info-text");

    if (sz)
        gtk_clipboard_set_text(gtk_clipboard_get(GDK_SELECTION_CLIPBOARD), sz, -1);
}

extern void
GTKShowBuildInfo(GtkWidget * UNUSED(pw), GtkWidget * pwParent)
{
    GtkWidget *pwDialog, *pwBox, *pwCopy;
    GString *gstInfo;
    const char *pch;

    pwDialog = GTKCreateDialog(_("SHARK - Version info"),DT_INFO, pwParent, DIALOG_FLAG_MODAL, NULL, NULL);
#if GTK_CHECK_VERSION(3,0,0)
    pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwBox = gtk_vbox_new(FALSE, 0);
#endif
    gtk_container_set_border_width(GTK_CONTAINER(pwBox), 8);

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwBox);

    box_append_compat(GTK_BOX(pwBox), SelectableLabel(pwDialog, VERSION_STRING), FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,0,0)
    box_append_compat(GTK_BOX(pwBox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
#else
    box_append_compat(GTK_BOX(pwBox), gtk_hseparator_new(), FALSE, FALSE, 4);
#endif

    gstInfo = g_string_new(VERSION_STRING "\n");
    while ((pch = GetBuildInfoString())) {
        box_append_compat(GTK_BOX(pwBox), gtk_label_new(gettext(pch)), FALSE, FALSE, 0);
        g_string_append_printf(gstInfo, "%s\n", gettext(pch));
    }

#if GTK_CHECK_VERSION(3,0,0)
    box_append_compat(GTK_BOX(pwBox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
#else
    box_append_compat(GTK_BOX(pwBox), gtk_hseparator_new(), FALSE, FALSE, 4);
#endif

    /* Copy button: puts the version and build information on the clipboard (for bug reports) */
    pwCopy = gtk_button_new_with_label(_("Copy"));
    g_object_set_data_full(G_OBJECT(pwCopy), "info-text", g_string_free(gstInfo, FALSE), g_free);
    g_signal_connect(G_OBJECT(pwCopy), "clicked", G_CALLBACK(CopyVersionInfo), NULL);
    box_append_compat(GTK_BOX(pwBox), pwCopy, FALSE, FALSE, 4);

    GTKRunDialog(pwDialog);
}

/* Stores names in credits so not duplicated in list at bottom */
static listOLD names;

static void
AddName(GtkWidget * pwBox, char *name, const char *type)
{
    char buf[255];
    if (type)
        sprintf(buf, "%s: %s", type, name);
    else
        strcpy(buf, name);

    box_append_compat(GTK_BOX(pwBox), gtk_label_new(buf), FALSE, FALSE, 0);
    ListInsert(&names, name);
}

static int
FindName(listOLD * pList, const char *name)
{
    listOLD *pl;
    for (pl = pList->plNext; pl != pList; pl = pl->plNext) {
        if (!strcmp(pl->p, name))
            return TRUE;
    }
    return FALSE;
}

extern void
GTKCommandShowCredits(GtkWidget * UNUSED(pw), GtkWidget * pwParent)
{
    GtkWidget *pwDialog;
    GtkWidget *pwBox;
    GtkWidget *pwMainHBox;
    GtkWidget *pwHBox = 0;
    GtkWidget *pwVBox;
    GtkWidget *pwScrolled;
    GtkWidget *treeview;
    GtkCellRenderer *renderer;
    GtkTreeViewColumn *column;
    GtkListStore *store;
    GtkTreeIter iter;
    int i = 0;
    credits *credit = &creditList[0];

    pwScrolled = gtk_scrolled_window_new(NULL, NULL);
    ListCreate(&names);

    pwDialog = GTKCreateDialog(_("SHARK - Credits"), DT_INFO, pwParent, DIALOG_FLAG_MODAL, NULL, NULL);

#if GTK_CHECK_VERSION(3,0,0)
    pwMainHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    pwMainHBox = gtk_hbox_new(FALSE, 0);
#endif

    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwMainHBox);

#if GTK_CHECK_VERSION(3,0,0)
    pwBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwBox = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwMainHBox), pwBox, FALSE, FALSE, 0);
    gtk_container_set_border_width(GTK_CONTAINER(pwBox), 8);

    /* SHARK first, then the GNU Backgammon credits unchanged */
    AddText(pwBox, "SHARK");
    AddText(pwBox, "Created by Caglar Ozturk");
    AddText(pwBox, "Developed in collaboration with Claude (Anthropic)");
    AddText(pwBox, SHARK_COPYRIGHT_LINE);
#if GTK_CHECK_VERSION(3,0,0)
    box_append_compat(GTK_BOX(pwBox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 8);
#else
    box_append_compat(GTK_BOX(pwBox), gtk_hseparator_new(), FALSE, FALSE, 8);
#endif
    AddText(pwBox, "Based on GNU Backgammon");

    while (credit->Title) {
        credEntry *ce;

        /* Two columns, so new hbox every-other one */
        if (i % 2 == 0) {
#if GTK_CHECK_VERSION(3,0,0)
            pwHBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
            pwHBox = gtk_hbox_new(FALSE, 0);
#endif
            box_append_compat(GTK_BOX(pwBox), pwHBox, TRUE, FALSE, 0);
        }
#if GTK_CHECK_VERSION(3,0,0)
        pwVBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
        pwVBox = gtk_vbox_new(FALSE, 0);
#endif
        box_append_compat(GTK_BOX(pwHBox), pwVBox, TRUE, FALSE, 0);

        AddText(pwVBox, _(credit->Title));

        ce = credit->Entry;
        while (ce->Name) {
            AddName(pwVBox, ce->Name, _(ce->Type));
            ce++;
        }
        if (i == 1)
#if GTK_CHECK_VERSION(3,0,0)
            box_append_compat(GTK_BOX(pwBox), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL), FALSE, FALSE, 4);
#else
            box_append_compat(GTK_BOX(pwBox), gtk_hseparator_new(), FALSE, FALSE, 4);
#endif
        credit++;
        i++;
    }

#if GTK_CHECK_VERSION(3,0,0)
    pwVBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pwVBox = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pwMainHBox), pwVBox, FALSE, FALSE, 0);

    AddText(pwVBox, _("Special thanks"));

    /* create list store */
    store = gtk_list_store_new(1, G_TYPE_STRING);

    /* add data to the list store */
    for (i = 0; ceCredits[i].Name; i++) {
        if (!FindName(&names, ceCredits[i].Name)) {
            gtk_list_store_append(store, &iter);
            gtk_list_store_set(store, &iter, 0, ceCredits[i].Name, -1);
        }
    }

    /* create tree view */
    treeview = gtk_tree_view_new_with_model(GTK_TREE_MODEL(store));
    g_object_unref(store);
    renderer = gtk_cell_renderer_text_new();
    column = gtk_tree_view_column_new_with_attributes(_("Contributors"), renderer, "text", 0, NULL);
    gtk_tree_view_append_column(GTK_TREE_VIEW(treeview), column);

    while (names.plNext->p)
        ListDelete(names.plNext);
    gtk_container_set_border_width(GTK_CONTAINER(pwVBox), 8);
    box_append_compat(GTK_BOX(pwVBox), pwScrolled, TRUE, TRUE, 0);
    gtk_widget_set_size_request(pwScrolled, 150, -1);
#if GTK_CHECK_VERSION(3, 8, 0)
    gtk_container_add(GTK_CONTAINER(pwScrolled), treeview);
#else
    gtk_scrolled_window_add_with_viewport(GTK_SCROLLED_WINDOW(pwScrolled), treeview);
#endif
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwScrolled), GTK_POLICY_NEVER, GTK_POLICY_ALWAYS);

    GTKRunDialog(pwDialog);
}

static void
GTKHelpAdd(GtkTreeStore * pts, GtkTreeIter * ptiParent, command * pc)
{
    GtkTreeIter ti;

    for (; pc->sz; pc++)
        if (pc->szHelp) {
            gtk_tree_store_append(pts, &ti, ptiParent);
            gtk_tree_store_set(pts, &ti, 0, pc->sz, 1, Q_(pc->szHelp), 2, pc, -1);
            if (pc->pc && pc->pc->sz)
                GTKHelpAdd(pts, &ti, pc->pc);
        }
}

static void
GTKHelpSelect(GtkTreeSelection * pts, gpointer UNUSED(p))
{
    GtkTreeModel *ptm;
    GtkTreeIter ti;
    command **apc;
    char szCommand[128], *pchCommand = szCommand, szUsage[128], *pchUsage = szUsage;

    if (gtk_tree_selection_get_selected(pts, &ptm, &ti)) {
        char *pLabel;

        GtkTreePath *ptp = gtk_tree_model_get_path(ptm, &ti);
        int c = gtk_tree_path_get_depth(ptp);

        apc = g_malloc(c * sizeof(command *));
        for (int i = c - 1;; i--) {
            gtk_tree_model_get(ptm, &ti, 2, apc + i, -1);
            if (!i)
                break;
            gtk_tree_path_up(ptp);
            gtk_tree_model_get_iter(ptm, &ti, ptp);
        }

        for (int i = 0; i < c; i++) {
            /* accumulate command and usage strings from path */
            /* FIXME use markup a la gtk_label_set_markup for this */
            const char *pch = apc[i]->sz;
            while (*pch)
                *pchCommand++ = *pchUsage++ = *pch++;
            *pchCommand++ = ' ';
            *pchCommand = 0;
            *pchUsage++ = ' ';
            *pchUsage = 0;

            if ((pch = apc[i]->szUsage)) {
                while (*pch)
                    *pchUsage++ = *pch++;
                *pchUsage++ = ' ';
                *pchUsage = 0;
            }
        }

/* Use szUsage as is, at this point it has already been translated by GTKHelpAdd() */

        pLabel = g_strdup_printf("%s - %s\n\n%s %s%s\n", szCommand,
                                 gettext(apc[c - 1]->szHelp), _("Usage:"), szUsage,
                                 (apc[c - 1]->pc && apc[c - 1]->pc->sz) ? _(" <subcommand>") : "");
        gtk_label_set_text(GTK_LABEL(pwHelpLabel), pLabel);
        g_free(pLabel);

        g_free(apc);
        gtk_tree_path_free(ptp);
    } else
        gtk_label_set_text(GTK_LABEL(pwHelpLabel), NULL);
}

extern void
GTKHelp(char *sz)
{
    static GtkWidget *pw = NULL;
    GtkWidget *pwPaned, *pwScrolled;
    GtkTreeStore *pts;
    GtkTreeIter ti, tiSearch;
    GtkTreePath *ptp, *ptpExpand;
    GtkTreeSelection *treeSelection;
    char *pch;
    command *pc, *pcTest, *pcStart;
    int i, c, *pn;
    void (*pf) (char *);

    if (pw) {
        gtk_window_present(GTK_WINDOW(pw));
        return;
    }

    pts = gtk_tree_store_new(3, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_POINTER);

    GTKHelpAdd(pts, NULL, acTop);

    pw = GTKCreateDialog(_("Help - command reference"), DT_INFO, NULL, DIALOG_FLAG_NONE, NULL, NULL);
    g_object_add_weak_pointer(G_OBJECT(pw), (void *) &pw);
    gtk_window_set_title(GTK_WINDOW(pw), _("Help - command reference"));
    gtk_window_set_default_size(GTK_WINDOW(pw), 500, 400);

    g_signal_connect_swapped(pw, "response", G_CALLBACK(gtk_widget_destroy), pw);

#if GTK_CHECK_VERSION(3,0,0)
    pwPaned = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_hexpand(pwPaned, TRUE);
#else
    pwPaned = gtk_vpaned_new();
#endif

    gtk_container_add(GTK_CONTAINER(DialogArea(pw, DA_MAIN)), pwPaned);

    gtk_paned_pack1(GTK_PANED(pwPaned), pwScrolled = gtk_scrolled_window_new(NULL, NULL), TRUE, FALSE);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(pwScrolled), GTK_SHADOW_IN);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwScrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(pwScrolled), pwHelpTree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(pts)));
    treeSelection = gtk_tree_view_get_selection(GTK_TREE_VIEW(pwHelpTree));

    g_object_unref(G_OBJECT(pts));
    gtk_tree_view_set_headers_visible(GTK_TREE_VIEW(pwHelpTree), FALSE);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(pwHelpTree), 0, NULL, gtk_cell_renderer_text_new(),
                                                "text", 0, NULL);
    gtk_tree_view_insert_column_with_attributes(GTK_TREE_VIEW(pwHelpTree), 1, NULL, gtk_cell_renderer_text_new(),
                                                "text", 1, NULL);
    g_signal_connect(G_OBJECT(treeSelection), "changed", G_CALLBACK(GTKHelpSelect), NULL);

    gtk_paned_pack2(GTK_PANED(pwPaned), pwHelpLabel = gtk_label_new(NULL), FALSE, FALSE);
    gtk_label_set_selectable(GTK_LABEL(pwHelpLabel), TRUE);

    gtk_widget_show_all(pw);

    gtk_tree_model_get_iter_first(GTK_TREE_MODEL(pts), &ti);
    tiSearch = ti;
    pc = acTop;
    c = 0;
    while (pc && sz && (pch = NextToken(&sz))) {
        size_t cch;

        pcStart = pc;
        cch = strlen(pch);
        for (; pc->sz; pc++)
            if (!StrNCaseCmp(pch, pc->sz, cch))
                break;

        if (!pc->sz)
            break;

        if (!pc->szHelp) {
            /* they gave a synonym; find the canonical version */
            pf = pc->pf;
            for (pc = pcStart; pc->sz; pc++)
                if (pc->pf == pf && pc->szHelp)
                    break;

            if (!pc->sz)
                break;
        }

        do
            gtk_tree_model_get(GTK_TREE_MODEL(pts), &tiSearch, 2, &pcTest, -1);
        while (pcTest != pc && gtk_tree_model_iter_next(GTK_TREE_MODEL(pts), &tiSearch));

        if (pcTest == pc) {
            /* found!  now try the next level down... */
            c++;
            ti = tiSearch;
            pc = pc->pc;
            gtk_tree_model_iter_children(GTK_TREE_MODEL(pts), &tiSearch, &ti);
        } else
            break;
    }

    ptp = gtk_tree_model_get_path(GTK_TREE_MODEL(pts), &ti);
    pn = gtk_tree_path_get_indices(ptp);
    ptpExpand = gtk_tree_path_new();
    for (i = 0; i < c; i++) {
        gtk_tree_path_append_index(ptpExpand, pn[i]);
        gtk_tree_view_expand_row(GTK_TREE_VIEW(pwHelpTree), ptpExpand, FALSE);
    }
    gtk_tree_selection_select_iter(treeSelection, &ti);
    gtk_tree_view_scroll_to_cell(GTK_TREE_VIEW(pwHelpTree), ptp, NULL, TRUE, 0.5, 0);
    gtk_tree_view_set_cursor(GTK_TREE_VIEW(pwHelpTree), ptp, NULL, FALSE);
    gtk_tree_path_free(ptp);
    gtk_tree_path_free(ptpExpand);
}

static void
GTKBearoffProgressCancel(void)
{
    raise(SIGINT);
    exit(EXIT_FAILURE);
}

/* Show a dialog box with a progress bar to be used during initialisation
 * if a heuristic bearoff database must be created.  Most of GNUbg hasn't
 * been initialised yet, so this function is restricted in many ways. */
extern void
GTKBearoffProgress(int i)
{

    static GtkWidget *pwDialog, *pw;
    gchar *gsz;

    if (!pwDialog) {
#if !GTK_CHECK_VERSION(3,0,0)
        static GtkWidget *pwAlign;
#endif

        pwDialog =
            GTKCreateDialog(_("SHARK"), DT_INFO, NULL, DIALOG_FLAG_MODAL | DIALOG_FLAG_NOTIDY, NULL, NULL);
        gtk_window_set_role(GTK_WINDOW(pwDialog), "progress");
        gtk_window_set_type_hint(GTK_WINDOW(pwDialog), GDK_WINDOW_TYPE_HINT_DIALOG);
        g_signal_connect(G_OBJECT(pwDialog), "destroy", G_CALLBACK(GTKBearoffProgressCancel), NULL);

#if GTK_CHECK_VERSION(3,0,0)
        box_append_compat(GTK_BOX(DialogArea(pwDialog, DA_MAIN)),
                           pw = gtk_progress_bar_new(), TRUE, TRUE, 8);
        gtk_widget_set_halign(pw, GTK_ALIGN_FILL);
        gtk_widget_set_valign(pw, GTK_ALIGN_CENTER);
#else
        box_append_compat(GTK_BOX(DialogArea(pwDialog, DA_MAIN)),
                           pwAlign = gtk_alignment_new(0.5, 0.5, 1, 0), TRUE, TRUE, 8);
        gtk_container_add(GTK_CONTAINER(pwAlign), pw = gtk_progress_bar_new());
#endif

        gtk_widget_show_all(pwDialog);
    }

    gsz = g_strdup_printf(_("Generating bearoff database (%.0f %%)"), i / 542.64);
    gtk_progress_bar_set_text(GTK_PROGRESS_BAR(pw), gsz);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(pw), i / 54264.0);
    g_free(gsz);

    if (i >= 54000) {
        g_signal_handlers_disconnect_by_func(G_OBJECT(pwDialog), (gpointer) G_CALLBACK(GTKBearoffProgressCancel), NULL);

        gtk_widget_destroy(pwDialog);
    }

    ProcessEvents();
}

static void enable_sub_menu(GtkWidget * pw, int f);     /* for recursion */

static void
enable_menu(GtkWidget * pw, int f)
{

    GtkMenuItem *pmi = GTK_MENU_ITEM(pw);

    if (gtk_menu_item_get_submenu(pmi))
        enable_sub_menu(gtk_menu_item_get_submenu(pmi), f);
    else
        gtk_widget_set_sensitive(pw, f);
}

static inline void
my_enable_menu(gpointer data, gpointer user_data)
{
    enable_menu((GtkWidget *) data, GPOINTER_TO_INT(user_data));
}

static void
enable_sub_menu(GtkWidget * pw, int f)
{
    GList *pl;

    GtkMenuShell *pms = GTK_MENU_SHELL(pw);
    g_list_foreach(pl = gtk_container_get_children(GTK_CONTAINER(pms)), my_enable_menu, GINT_TO_POINTER(f));

    g_list_free(pl);
}

/* A global setting has changed; update entry in Settings menu if necessary. */
extern void
GTKSet(void *p)
{

    BoardData *bd = BOARD(pwBoard)->board_data;

    if (p == &fSound || p == &fAutoRoll || p == &fGUIAutoConfirm || p == &gui_show_pips || p == &fClockwise
        || p == &animGUI || p == &nGUIAnimSpeed)
        GTKQuickSettingsSync();     /* the switches of the left menu follow the setting */
    if (p == &fGUILeftMenu)
        GTKLeftMenuSync();
    if (p == &fGUIClassicMenu)
        GTKClassicMenuSync();
    if (p == &fGUIDeveloper)
        GTKUpdateMainTitle(NULL);

    if (p == ap) {
        /* Handle the player names. */
        gtk_label_set_text(GTK_LABEL
                           (gtk_bin_get_child
                            (GTK_BIN(gtk_ui_manager_get_widget(puim, "/MainMenu/GameMenu/SetTurnMenu/SetTurnPlayer0")
                             ))), (ap[0].szName));
        gtk_label_set_text(GTK_LABEL
                           (gtk_bin_get_child
                            (GTK_BIN(gtk_ui_manager_get_widget(puim, "/MainMenu/GameMenu/SetTurnMenu/SetTurnPlayer1")
                             ))), (ap[1].szName));
        GL_SetNames();

        GTKRegenerateGames();

    } else if (p == &ms.fJacoby) {
        bd->jacoby_flag = ms.fJacoby;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->jacoby), bd->jacoby_flag);
        ShowBoard();

    } else if (p == &ms.fTurn) {
        /* Handle the player on roll. */
        fAutoCommand = TRUE;
        if (ms.fTurn >= 0) {
            if (ms.fTurn)
                gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim,
                                                                                             "/MainMenu/GameMenu/SetTurnMenu/SetTurnPlayer0")),
                                               TRUE);
            else
                gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim,
                                                                                             "/MainMenu/GameMenu/SetTurnMenu/SetTurnPlayer1")),
                                               TRUE);
            enable_menu(gtk_ui_manager_get_widget(puim, "/MainMenu/GameMenu/Roll"), ms.fMove == ms.fTurn
                        && ap[ms.fMove].pt == PLAYER_HUMAN);
        }
        fAutoCommand = FALSE;
    } else if (p == &ms.gs) {
        /* Handle the game state. */
        fAutoCommand = TRUE;

        board_set_playing(BOARD(pwBoard), plGame != NULL);
        ToolbarSetPlaying(pwToolbar, plGame != NULL);

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/FileMenu/Save"), plGame != NULL);
        enable_menu(gtk_ui_manager_get_widget(puim, "/MainMenu/GameMenu"), ms.gs == GAME_PLAYING);
        if (ms.fTurn >= 0)
            enable_menu(gtk_ui_manager_get_widget(puim,
                                                  "/MainMenu/GameMenu/Roll"),
                        ms.fMove == ms.fTurn && ap[ms.fMove].pt == PLAYER_HUMAN);

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/NextRoll"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/PreviousRoll"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/NextMarkedMove"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/GoMenu/PreviousMarkedMove"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/NextGame"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/PreviousGame"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/NextCMarkedMove"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/GoMenu/PreviousCMarkedMove"), plGame != NULL);

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/FileMenu/MatchInfo"), !ListEmpty(&lMatch));
        enable_menu(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu"), ms.gs == GAME_PLAYING);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/AnalyseFile"), TRUE);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/BatchAnalyse"), TRUE);

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/AnalyseMove"),
                                 plLastMove && plLastMove->plNext && plLastMove->plNext->p);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/AnalyseGame"), plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/AnalyseMatch"), !ListEmpty(&lMatch));

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/ClearAnalysisMenu/Move"),
                                 plLastMove && plLastMove->plNext && plLastMove->plNext->p);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/ClearAnalysisMenu/Game"),
                                 plGame != NULL);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget
                                 (puim, "/MainMenu/AnalyseMenu/ClearAnalysisMenu/MatchOrSession"), !ListEmpty(&lMatch));

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/MatchOrSessionStats"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/MatchEquityTable"), TRUE);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/EvaluationSpeed"), TRUE);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/GameMenu/SwapPlayers"), !ListEmpty(&lMatch));

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkCubeMenu/Clear"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkCubeMenu/Show"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkMoveMenu/Clear"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkMoveMenu/Show"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkGameMenu/Clear"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkGameMenu/Show"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkMatchMenu/Clear"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/CMarkMenu/CMarkMatchMenu/Show"),
                                 !ListEmpty(&lMatch));

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/RolloutMenu/Cube"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/RolloutMenu/Move"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/RolloutMenu/Game"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/RolloutMenu/Match"),
                                 !ListEmpty(&lMatch));

        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim,
                                                           "/MainMenu/AnalyseMenu/AddMatchOrSessionStatsToDB"),
                                 !ListEmpty(&lMatch));
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/ShowRecords"), TRUE);
        gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/PlotHistory"), TRUE);

        /* disabling everything when we analyze a game in the background */

        if(fBackgroundAnalysis){
            gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/FileMenu/"), !fAnalysisRunning);
            gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/EditMenu/"), !fAnalysisRunning);
            gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GameMenu/"), !fAnalysisRunning);
            gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/AnalyseMenu/"), !fAnalysisRunning);
            gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/SettingsMenu/"), !fAnalysisRunning);
            // gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/GoMenu/"), !fAnalysisRunning);
            // gtk_widget_set_sensitive(gtk_ui_manager_get_widget(puim, "/MainMenu/HelpMenu/"), !fAnalysisRunning);
        }

        fAutoCommand = FALSE;
    } else if (p == &ms.fCrawford) {
        bd->crawford_game = ms.fCrawford;
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(bd->crawford), ms.fCrawford);
        ShowBoard();            /* this is overkill, but it works */
    } else if (p == &fAutoRoll) {
        GTKUpdateMatchCard();   /* Auto Roll switch on the match card */
    } else if (p == &ms.nCube) {
        GTKUpdateMatchCard();   /* cube value on the match card */
        ShowBoard();            /* this is overkill, but it works */
    } else if (IsPanelShowVar(WINDOW_ANNOTATION, p)) {
        ShowHidePanel(WINDOW_ANNOTATION);
    } else if (IsPanelShowVar(WINDOW_GAME, p)) {
        ShowHidePanel(WINDOW_GAME);
    } else if (IsPanelShowVar(WINDOW_ANALYSIS, p)) {
        ShowHidePanel(WINDOW_ANALYSIS);
    } else if (IsPanelShowVar(WINDOW_MESSAGE, p)) {
        ShowHidePanel(WINDOW_MESSAGE);
    } else if (IsPanelShowVar(WINDOW_THEORY, p)) {
        ShowHidePanel(WINDOW_THEORY);
    } else if (IsPanelShowVar(WINDOW_COMMAND, p)) {
        ShowHidePanel(WINDOW_COMMAND);
    } else if (p == &bd->rd->fDiceArea) {
        if (gtk_widget_get_realized(pwBoard)) {
#if defined(USE_BOARD3D)
            /* If in 3d mode may need to update sizes */
            if (display_is_3d(bd->rd))
                RecalcViewingVolume(bd);
            else
#endif
            {
                if (gtk_widget_get_realized(pwBoard)) {
                    if (gtk_widget_get_visible(bd->dice_area) && !bd->rd->fDiceArea)
                        gtk_widget_hide(bd->dice_area);
                    else if (!gtk_widget_get_visible(bd->dice_area) && bd->rd->fDiceArea)
                        gtk_widget_show_all(bd->dice_area);
                }
            }
        }
    } else if (p == &fShowIDs) {
        inCallback = TRUE;
        gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(gtk_ui_manager_get_widget(puim,
                                                                                     "/MainMenu/ViewMenu/ShowIDStatusBar")),
                                       fShowIDs);
        inCallback = FALSE;

        if (!fShowIDs)
            gtk_widget_hide(pwIDBox);
        else
            gtk_widget_show_all(pwIDBox);
    } else if (p == &gui_show_pips)
        ShowBoard();            /* this is overkill, but it works */
    else if (p == &fOutputWinPC) {
        MoveListRefreshSize();
    } else if (p == &showMoveListDetail) {
        if (pwMoveAnalysis && pwDetails)
            gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pwDetails), showMoveListDetail);
    } else if (p == &nAnalysisMovesShown) {
        if (plGame && pmrCurAnn)
            SetAnnotation(pmrCurAnn);       /* show the new number of moves */
    } else if (p == &fShowMoveArrows) {
        if (pwMoveAnalysis) {
            hintdata *phd = (hintdata *) g_object_get_data(G_OBJECT(pwMoveAnalysis), "user_data");

            if (phd && phd->pwArrows)
                gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(phd->pwArrows), fShowMoveArrows);
        }
        if (!fShowMoveArrows)
            board_clear_move_arrows();
    }
}


/* Match stats variables */
#define NUM_STAT_TYPES (FORMATGS_OVERALL - FORMATGS_ALL)

static char *aszStatHeading[NUM_STAT_TYPES] = {
    N_("Checker play Statistics:"),
    N_("Cube Statistics:"),
    N_("Luck Statistics:"),
    N_("Overall Statistics:")
};

static GtkWidget *statViews[NUM_STAT_TYPES], *statView;
static int numStatGames;
static GtkWidget *pwStatDialog;
int fGUIUseStatsPanel = TRUE;
static GtkWidget *pswList;
static GtkWidget *pwNotebook;

static void
AddList(char *pStr, GtkWidget * view, const char *pTitle)
{
    gchar *sz;
    GtkTreeIter iter;
    GtkTreeModel *model = gtk_tree_view_get_model(GTK_TREE_VIEW(view));

    sprintf(strchr(pStr, 0), "%s\n", pTitle);
    if (gtk_tree_model_get_iter_first(model, &iter))
        do {
            gtk_tree_model_get(model, &iter, 0, &sz, -1);
            sprintf(strchr(pStr, 0), "%-37s ", sz ? sz : "");
            gtk_tree_model_get(model, &iter, 1, &sz, -1);
            sprintf(strchr(pStr, 0), "%-20s ", sz ? sz : "");
            gtk_tree_model_get(model, &iter, 2, &sz, -1);
            sprintf(strchr(pStr, 0), "%-20s\n", sz ? sz : "");
        } while (gtk_tree_model_iter_next(model, &iter));
    sprintf(strchr(pStr, 0), "\n");
}

static void
CopyData(GtkWidget * UNUSED(pwNotebook), int page)
{
    char szOutput[4096];

    sprintf(szOutput, "%-37s %-20s %-20s\n", "", ap[0].szName, ap[1].szName);

    if (page == FORMATGS_CHEQUER || page == FORMATGS_ALL)
        AddList(szOutput, statViews[FORMATGS_CHEQUER], gettext(aszStatHeading[FORMATGS_CHEQUER]));
    if (page == FORMATGS_LUCK || page == FORMATGS_ALL)
        AddList(szOutput, statViews[FORMATGS_LUCK], gettext(aszStatHeading[FORMATGS_LUCK]));
    if (page == FORMATGS_CUBE || page == FORMATGS_ALL)
        AddList(szOutput, statViews[FORMATGS_CUBE], gettext(aszStatHeading[FORMATGS_CUBE]));
    if (page == FORMATGS_OVERALL || page == FORMATGS_ALL)
        AddList(szOutput, statViews[FORMATGS_OVERALL], gettext(aszStatHeading[FORMATGS_OVERALL]));

    TextToClipboard(szOutput);
}

static void
CopyPage(GtkWidget * UNUSED(pwWidget), GtkWidget * pwNotebook)
{
    switch (gtk_notebook_get_current_page(GTK_NOTEBOOK(pwNotebook))) {
    case 0:
        CopyData(pwNotebook, FORMATGS_OVERALL);
        break;
    case 1:
        CopyData(pwNotebook, FORMATGS_CHEQUER);
        break;
    case 2:
        CopyData(pwNotebook, FORMATGS_CUBE);
        break;
    case 3:
        CopyData(pwNotebook, FORMATGS_LUCK);
        break;
    }
}

static void
CopyAll(GtkWidget * UNUSED(pwWidget), GtkWidget * pwNotebook)
{
    CopyData(pwNotebook, FORMATGS_ALL);
}

static void
FillStats(const statcontext * psc, const matchstate * pms, const formatgs gs, GtkWidget * statView)
{

    GList *list = formatGS(psc, pms->nMatchTo, gs);
    GList *pl;
    GtkListStore *store = GTK_LIST_STORE(gtk_tree_view_get_model(GTK_TREE_VIEW(statView)));

    for (pl = g_list_first(list); pl; pl = g_list_next(pl)) {
        GtkTreeIter iter;
        char **aasz = pl->data;
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter, 0, aasz[0], 1, aasz[1], 2, aasz[2], -1);
    }
    freeGS(list);
}

static void
SetStats(const statcontext * psc)
{
    char *aszLine[] = { NULL, NULL, NULL };
    int i;
    GtkListStore *store;
    GtkTreeIter iter;

    for (i = 0; i < NUM_STAT_TYPES; ++i) {
        store = gtk_list_store_new(3, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
        gtk_tree_view_set_model(GTK_TREE_VIEW(statViews[i]), GTK_TREE_MODEL(store));
        FillStats(psc, &ms, i, statViews[i]);
        g_object_unref(store);
    }

    store = gtk_list_store_new(3, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    gtk_tree_view_set_model(GTK_TREE_VIEW(statView), GTK_TREE_MODEL(store));
    g_object_unref(store);
    aszLine[0] = gettext(aszStatHeading[FORMATGS_CHEQUER]);
    gtk_list_store_append(store, &iter);
    gtk_list_store_set(store, &iter, 0, aszLine[0], -1);
    FillStats(psc, &ms, FORMATGS_CHEQUER, statView);
    FillStats(psc, &ms, FORMATGS_LUCK, statView);

    aszLine[0] = gettext(aszStatHeading[FORMATGS_CUBE]);
    gtk_list_store_append(store, &iter);
    gtk_list_store_set(store, &iter, 0, aszLine[0], -1);
    FillStats(psc, &ms, FORMATGS_CUBE, statView);

    aszLine[0] = gettext(aszStatHeading[FORMATGS_OVERALL]);
    gtk_list_store_append(store, &iter);
    gtk_list_store_set(store, &iter, 0, aszLine[0], -1);
    FillStats(psc, &ms, FORMATGS_OVERALL, statView);
}

static const statcontext *
GetStatContext(int game)
{
    xmovegameinfo *pmgi;

    if (!game)
        return &scMatch;
    else {
        listOLD *plg, *pl = lMatch.plNext;
        for (int i = 1; i < game; i++)
            pl = pl->plNext;

        plg = pl->p;
        pmgi = &((moverecord *) plg->plNext->p)->g;
        return &pmgi->sc;
    }
}

static void
StatsSelectGame(GtkWidget * box, int UNUSED(i))
{
    int curStatGame = gtk_combo_box_get_active(GTK_COMBO_BOX(box));
    if (!curStatGame) {
        gtk_window_set_title(GTK_WINDOW(pwStatDialog), _("Statistics for all games"));
    } else {
        char sz[100];
        sprintf(sz, _("Statistics for game %d"), curStatGame);
        gtk_window_set_title(GTK_WINDOW(pwStatDialog), sz);
    }
    SetStats(GetStatContext(curStatGame));
}

static void
StatsPreviousGame(GtkWidget * UNUSED(button), GtkWidget * combo)
{
    int i = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
    if (i > 0)
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), i - 1);
}

static void
StatsNextGame(GtkWidget * UNUSED(button), GtkWidget * combo)
{
    int i = gtk_combo_box_get_active(GTK_COMBO_BOX(combo));
    if (i < numStatGames)
        gtk_combo_box_set_active(GTK_COMBO_BOX(combo), gtk_combo_box_get_active(GTK_COMBO_BOX(combo)) + 1);
}

static GtkWidget *
AddNavigation(GtkWidget * pvbox)
{
    GtkWidget *phbox, *pw, *box, *icon;
    char sz[128];
    int anFinalScore[2];
    listOLD *pl;

    box = gtk_combo_box_text_new();

    if (getFinalScore(anFinalScore))
        sprintf(sz, _("All games: %s %d, %s %d"), ap[0].szName, anFinalScore[0], ap[1].szName, anFinalScore[1]);
    else
        sprintf(sz, _("All games: %s, %s"), ap[0].szName, ap[1].szName);
#if GTK_CHECK_VERSION(3,0,0)
    phbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
#else
    phbox = gtk_hbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pvbox), phbox, FALSE, FALSE, 4);

#if GTK_CHECK_VERSION(3,14,0)
    icon = gtk_image_new_from_icon_name("go_prev_game_24",
                                        GTK_ICON_SIZE_LARGE_TOOLBAR);
#else
    icon = gtk_image_new_from_stock(GNUBG_STOCK_GO_PREV_GAME,
                                    GTK_ICON_SIZE_LARGE_TOOLBAR);
#endif
    pw = button_from_image(icon);

    g_signal_connect(G_OBJECT(pw), "clicked", G_CALLBACK(StatsPreviousGame), box);
    box_append_compat(GTK_BOX(phbox), pw, FALSE, FALSE, 0);
    gtk_widget_set_tooltip_text(pw, _("Move back to the previous game"));

#if GTK_CHECK_VERSION(3,14,0)
    icon = gtk_image_new_from_icon_name("go_next_game_24",
                                        GTK_ICON_SIZE_LARGE_TOOLBAR);
#else
    icon = gtk_image_new_from_stock(GNUBG_STOCK_GO_NEXT_GAME,
                                    GTK_ICON_SIZE_LARGE_TOOLBAR);
#endif
    pw = button_from_image(icon);

    g_signal_connect(G_OBJECT(pw), "clicked", G_CALLBACK(StatsNextGame), box);
    box_append_compat(GTK_BOX(phbox), pw, FALSE, FALSE, 4);
    gtk_widget_set_tooltip_text(pw, _("Move ahead to the next game"));

    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(box), sz);
    numStatGames = 0;
    for (pl = lMatch.plNext; pl->p; pl = pl->plNext) {
        listOLD *plg = pl->p;
        moverecord *pmr = plg->plNext->p;
        numStatGames++;

        sprintf(sz, _("Game %d: %s %d, %s %d"), pmr->g.i + 1, ap[0].szName,
                pmr->g.anScore[0], ap[1].szName, pmr->g.anScore[1]);
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(box), sz);
    }
    g_signal_connect(G_OBJECT(box), "changed", G_CALLBACK(StatsSelectGame), NULL);
    box_append_compat(GTK_BOX(phbox), box, TRUE, TRUE, 4);

    return box;
}

static void
toggle_fGUIUseStatsPanel(GtkWidget * widget, GtkWidget * UNUSED(pw))
{
    fGUIUseStatsPanel = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(widget));

    if (fGUIUseStatsPanel) {
        gtk_widget_hide(pswList);
        gtk_widget_show(pwNotebook);
    } else {
        gtk_widget_hide(pwNotebook);
        gtk_widget_show(pswList);
    }
}

static void
StatcontextCopy(GtkWidget * UNUSED(pw), GtkTreeView * view)
{
    static char szOutput[4096];
    GtkTreeSelection *selection;
    GtkTreeModel *model;
    GList *row;
    GList *rows;

    selection = gtk_tree_view_get_selection(view);

    if (gtk_tree_selection_count_selected_rows(selection) < 1)
        return;

    sprintf(szOutput, "%-37s %-20s %-20s\n", "", ap[0].szName, ap[1].szName);

    rows = gtk_tree_selection_get_selected_rows(selection, &model);

    for (row = rows; row; row = row->next) {
        GtkTreeIter iter;
        gchar *sz;
        GtkTreePath *path = row->data;
        gtk_tree_model_get_iter(model, &iter, path);

        gtk_tree_model_get(model, &iter, 0, &sz, -1);
        sprintf(strchr(szOutput, 0), "%-37s ", sz ? sz : "");
        g_free(sz);

        gtk_tree_model_get(model, &iter, 1, &sz, -1);
        sprintf(strchr(szOutput, 0), "%-20s ", sz ? sz : "");
        g_free(sz);

        gtk_tree_model_get(model, &iter, 2, &sz, -1);
        sprintf(strchr(szOutput, 0), "%-20s\n", sz ? sz : "");
        g_free(sz);

        gtk_tree_path_free(path);
    }
    g_list_free(rows);
    GTKTextToClipboard(szOutput);
}


static GtkWidget *
CreateList(void)
{
    int i;
    GtkWidget *view;
    GtkWidget *copyMenu;
    GtkWidget *menu_item;

    view = gtk_tree_view_new();

    for (i = 0; i < 3; i++) {
        GtkCellRenderer *renderer;
        GtkTreeViewColumn *column;
        renderer = gtk_cell_renderer_text_new();
        g_object_set(renderer, "xalign", 1.0, NULL);
        column = gtk_tree_view_column_new_with_attributes("", renderer, "text", i, NULL);
        gtk_tree_view_column_set_alignment(column, 0.97f);
        gtk_tree_view_append_column(GTK_TREE_VIEW(view), column);
    }
    gtk_tree_view_column_set_title(gtk_tree_view_get_column(GTK_TREE_VIEW(view), 1), underscore_escape(ap[0].szName));
    gtk_tree_view_column_set_title(gtk_tree_view_get_column(GTK_TREE_VIEW(view), 2), underscore_escape(ap[1].szName));
    gtk_tree_selection_set_mode(gtk_tree_view_get_selection(GTK_TREE_VIEW(view)), GTK_SELECTION_MULTIPLE);
    /* list view (selections) */
    copyMenu = gtk_menu_new();

    menu_item = gtk_menu_item_new_with_label(_("Copy selection"));
    gtk_menu_shell_append(GTK_MENU_SHELL(copyMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(StatcontextCopy), view);

    menu_item = gtk_menu_item_new_with_label(_("Copy all"));
    gtk_menu_shell_append(GTK_MENU_SHELL(copyMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(CopyAll), pwNotebook);

    g_signal_connect(G_OBJECT(view), "button-press-event", G_CALLBACK(ContextMenu), copyMenu);

    return view;
}

static void
stat_dialog_map(GtkWidget * UNUSED(window), GtkWidget * pwUsePanels)
{
    toggle_fGUIUseStatsPanel(pwUsePanels, 0);
}

/* Credit: partly based on http://kapo-cpp.blogspot.com */

extern void drawArrow(cairo_t *cr, double start_x, double start_y, double end_x, double end_y)
{
    double angle = atan2(end_y - start_y, end_x - start_x) + M_PI;
    double dist = sqrt((start_x - end_x) * (start_x - end_x) + (start_y - end_y) * (start_y - end_y));
    double side = MIN(6.0, 0.5 * dist);
    double degrees = 0.6;

    double x1 = end_x + side * cos(angle - degrees);
    double y1 = end_y + side * sin(angle - degrees);
    double x2 = end_x + side * cos(angle + degrees);
    double y2 = end_y + side * sin(angle + degrees);

    cairo_move_to(cr, start_x, start_y);
    cairo_line_to(cr, end_x,end_y);
    cairo_stroke(cr);

    cairo_move_to(cr, end_x, end_y);
    cairo_line_to(cr, x1, y1);
    cairo_line_to(cr, x2, y2);
    cairo_line_to(cr, end_x, end_y);
    cairo_fill(cr);
    // cairo_stroke (cr);

    // g_message("arrow: %f %f %f %f",x1,y1,x2,y2);
}

/* The old Statistics dialog (a list of numbers). It is not used any more unless the environment variable
 * GNUBG_OLD_STATS is set; see GTKDumpStatcontext below. */
static void
GTKDumpStatcontextOld(int game)
{
    GtkWidget *copyMenu, *menu_item, *pvbox, *pwUsePanels;
    GtkWidget *navi_combo;

    /* the 3D graph seems buggy and makes gnubg crash, removing for now */

#if defined(USE_BOARD3D)
    int graph3d = 1;
    int i;
    GtkWidget *pw;
    listOLD *pl;
    GraphData *gd = NULL;
    if (graph3d) {
        gd = CreateGraphData();
    }
#endif

    /* Here we had many issues. This statistics window calls the MWC window.
     * - Making both non-modal was causing crashes when closing them.
     * - Making both modal was causing a "blackhole" whereby we could open
     *   the stats window once but not twice
     * - Using different modalities causes usability problems
     * - A solution was found by making both non-modal, but replacing here
     *   the "GTKRunDialog()" at the end by "gtk_widget_show_all()".
     * - Alas, it turns out it prevents the graph from displaying.
     * - Finally (for now), another solution consists of making both
     *   windows modal, and using "GTKRunDialog()" in both. Not sure why,
     *   but it finally works.
     */

    pwStatDialog = GTKCreateDialog("", DT_INFO, NULL, DIALOG_FLAG_MODAL, G_CALLBACK(gtk_widget_destroy), NULL);
    // pwStatDialog = GTKCreateDialog("", DT_INFO, NULL, DIALOG_FLAG_NONE, G_CALLBACK(gtk_widget_destroy), NULL);

    pwNotebook = gtk_notebook_new();
    gtk_notebook_set_scrollable(GTK_NOTEBOOK(pwNotebook), TRUE);
    gtk_notebook_popup_disable(GTK_NOTEBOOK(pwNotebook));

#if GTK_CHECK_VERSION(3,0,0)
    pvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
#else
    pvbox = gtk_vbox_new(FALSE, 0);
#endif
    box_append_compat(GTK_BOX(pvbox), pwNotebook, TRUE, TRUE, 0);

    gtk_notebook_append_page(GTK_NOTEBOOK(pwNotebook), statViews[FORMATGS_OVERALL] = CreateList(),
                             gtk_label_new(_("Overall")));

    gtk_notebook_append_page(GTK_NOTEBOOK(pwNotebook), statViews[FORMATGS_CHEQUER] = CreateList(),
                             gtk_label_new(_("Checker play")));

    gtk_notebook_append_page(GTK_NOTEBOOK(pwNotebook), statViews[FORMATGS_CUBE] = CreateList(),
                             gtk_label_new(_("Cube decisions")));

    gtk_notebook_append_page(GTK_NOTEBOOK(pwNotebook), statViews[FORMATGS_LUCK] = CreateList(),
                             gtk_label_new(_("Luck")));

    statView = CreateList();

    pswList = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pswList), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(pswList), statView);

    box_append_compat(GTK_BOX(pvbox), pswList, TRUE, TRUE, 0);

    navi_combo = AddNavigation(pvbox);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwStatDialog, DA_MAIN)), pvbox);

#if defined(USE_BOARD3D)
    SetNumGames(gd, numStatGames);

    pl = lMatch.plNext;
    for (i = 0; i < numStatGames; i++) {
        listOLD *plg = pl->p;
        moverecord *mr = plg->plNext->p;
        xmovegameinfo *pmgi = &mr->g;
        AddGameData(gd, i, &pmgi->sc);
        pl = pl->plNext;
    }
    /* Total values */
    AddGameData(gd, i, &scMatch);

    pw = StatGraph(gd);
    if (pw != NULL) {
        gtk_notebook_append_page(GTK_NOTEBOOK(pwNotebook), pw, gtk_label_new(_("Graph")));
        gtk_widget_set_tooltip_text(pw, _("This graph shows the total error rates per game for each player."
                                          " The games are along the bottom and the error rates up the side."
                                          " Checker error in green, cube error in blue."));
    }
#endif

    pwUsePanels = gtk_check_button_new_with_label(_("Split statistics into panels"));
    gtk_widget_set_tooltip_text(pwUsePanels, _("Show data in a single list or split into several panels"));
    box_append_compat(GTK_BOX(pvbox), pwUsePanels, FALSE, FALSE, 0);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pwUsePanels), fGUIUseStatsPanel);
    g_signal_connect(G_OBJECT(pwUsePanels), "toggled", G_CALLBACK(toggle_fGUIUseStatsPanel), NULL);

    /* list view (selections) */
    copyMenu = gtk_menu_new();

    menu_item = gtk_menu_item_new_with_label(_("Copy selection"));
    gtk_menu_shell_append(GTK_MENU_SHELL(copyMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(StatcontextCopy), statView);

    menu_item = gtk_menu_item_new_with_label(_("Copy all"));
    gtk_menu_shell_append(GTK_MENU_SHELL(copyMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(CopyAll), pwNotebook);

    g_signal_connect(G_OBJECT(statView), "button-press-event", G_CALLBACK(ContextMenu), copyMenu);

    /* dialog size */
    if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pwUsePanels)))
        gtk_window_set_default_size(GTK_WINDOW(pwStatDialog), 0, 300);
    else {
        GtkRequisition req;
#if GTK_CHECK_VERSION(3,0,0)
        gtk_widget_get_preferred_size(GTK_WIDGET(pwStatDialog), &req, NULL);
#else
        gtk_widget_size_request(GTK_WIDGET(pwStatDialog), &req);
#endif
        if (req.height < 600)
            gtk_window_set_default_size(GTK_WINDOW(pwStatDialog), 0, 600);
    }

    copyMenu = gtk_menu_new();

    menu_item = gtk_menu_item_new_with_label(_("Copy page"));
    gtk_menu_shell_append(GTK_MENU_SHELL(copyMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(CopyPage), pwNotebook);

    menu_item = gtk_menu_item_new_with_label(_("Copy all pages"));
    gtk_menu_shell_append(GTK_MENU_SHELL(copyMenu), menu_item);
    gtk_widget_show(menu_item);
    g_signal_connect(G_OBJECT(menu_item), "activate", G_CALLBACK(CopyAll), pwNotebook);

    g_signal_connect(G_OBJECT(pwNotebook), "button-press-event", G_CALLBACK(ContextMenu), copyMenu);

    gtk_combo_box_set_active(GTK_COMBO_BOX(navi_combo), game);

    g_signal_connect(pwStatDialog, "map", G_CALLBACK(stat_dialog_map), pwUsePanels);

    // gtk_widget_show_all (pwStatDialog);
    GTKRunDialog(pwStatDialog); // <-- causes issues!

#if defined(USE_BOARD3D)
    TidyGraphData(gd);
#endif
}

/* ===================================================================================================
 * Game Review: the new look of the statistics (summary page + four detail pages, for the whole match or
 * for one game). The page is rebuilt completely whenever the game or the page changes.
 * =================================================================================================== */

static GtkWidget *pwRevDlg = NULL, *pwRevBox = NULL;   /* the summary window */
static GtkWidget *pwDetDlg = NULL, *pwDetBox = NULL;   /* the details window (opened by the Details button) */
static int nRevGame = 0;        /* 0 = whole match, 1... = that game */
static int nRevPage = 0;        /* page of the details window: 0 = Overall, 1 = Checker play, 2 = Cube play, 3 = Luck */

static void
RevClass(GtkWidget * w, const char *cls)
{
    gtk_style_context_add_class(gtk_widget_get_style_context(w), cls);
}

static GtkWidget *
RevLabel(const char *text, const char *cls, float xalign)
{
    GtkWidget *l = gtk_label_new(text);

    gtk_label_set_xalign(GTK_LABEL(l), xalign);
    if (cls)
        RevClass(l, cls);
    return l;
}

static void RevRebuild(void);

static gboolean
RevRebuildIdle(gpointer UNUSED(p))
{
    if (pwRevDlg || pwDetDlg)
        RevRebuild();
    return FALSE;
}

static void
RevSchedule(void)
{
    g_idle_add(RevRebuildIdle, NULL);
}

static int
RevGameCount(void)
{
    int n = 0;
    listOLD *pl;

    for (pl = lMatch.plNext; pl->p; pl = pl->plNext)
        n++;
    return n;
}

/* the arrows below the card: one game back (-1) or forward (+1); game 0 is the whole match */
static void
RevStep(GtkWidget * UNUSED(pw), gpointer data)
{
    const int n = nRevGame + GPOINTER_TO_INT(data);

    if (n < 0 || n > RevGameCount())
        return;
    nRevGame = n;
    RevSchedule();
}

static void
RevShowPage(GtkWidget * UNUSED(pw), gpointer data)
{
    nRevPage = GPOINTER_TO_INT(data);
    RevSchedule();
}

static void
RevBack(GtkWidget * UNUSED(pw), gpointer UNUSED(data))
{
    if (pwRevDlg)
        gtk_widget_destroy(pwRevDlg);
}

static void
RevCloseDetails(GtkWidget * UNUSED(pw), gpointer UNUSED(data))
{
    if (pwDetDlg)
        gtk_widget_destroy(pwDetDlg);
}

/* "Whole match" or "Game n" between two arrows, at the bottom of the window */
static void
RevStepper(GtkWidget * box)
{
    GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14), *pw;
    char *sz = nRevGame ? g_strdup_printf(_("Game %d"), nRevGame) : g_strdup(_("Whole match"));

    pw = gtk_button_new_with_label("\342\200\271");
    RevClass(pw, "gr-arrow");
    gtk_widget_set_sensitive(pw, nRevGame > 0);
    g_signal_connect(pw, "clicked", G_CALLBACK(RevStep), GINT_TO_POINTER(-1));
    gtk_box_pack_start(GTK_BOX(hb), pw, FALSE, FALSE, 0);

    pw = RevLabel(sz, "gr-stepper", 0.5f);
    g_free(sz);
    gtk_widget_set_size_request(pw, 170, -1);
    gtk_box_pack_start(GTK_BOX(hb), pw, FALSE, FALSE, 0);

    pw = gtk_button_new_with_label("\342\200\272");
    RevClass(pw, "gr-arrow");
    gtk_widget_set_sensitive(pw, nRevGame < RevGameCount());
    g_signal_connect(pw, "clicked", G_CALLBACK(RevStep), GINT_TO_POINTER(1));
    gtk_box_pack_start(GTK_BOX(hb), pw, FALSE, FALSE, 0);

    gtk_widget_set_halign(hb, GTK_ALIGN_CENTER);
    gtk_box_pack_end(GTK_BOX(box), hb, FALSE, FALSE, 4);
}

static void RevOpenDetails(GtkWidget * pw, gpointer data);

/* PR of one player: what = 0 overall, 1 checker play, 2 cube decisions; FALSE when nothing was counted */
static int
RevPR(const statcontext * psc, int p, int what, double *pr)
{
    int n;
    float e;

    if (what == 0) {
        n = psc->anPRDecisions[p];
        e = psc->arPRError[p];
    } else if (what == 1) {
        n = psc->anPRDecisions[p] - psc->anPRCubeDecisions[p];
        e = psc->arPRError[p] - psc->arPRCubeError[p];
    } else {
        n = psc->anPRCubeDecisions[p];
        e = psc->arPRCubeError[p];
    }
    if (n <= 0)
        return FALSE;
    *pr = 500.0 * (double) e / (double) n;
    return TRUE;
}

/* equity loss ("Error total" of the old statistics): EMG, and the MWC in brackets in a match */
static char *
RevEquityLoss(const statcontext * psc, int p, int what)
{
    float aaaar[3][2][2][2];
    int idx = what == 0 ? COMBINED : (what == 1 ? CHEQUERPLAY : CUBEDECISION);
    float rn, ru;

    if (!(what == 0 ? (psc->fMoves || psc->fCube) : (what == 1 ? psc->fMoves : psc->fCube)))
        return g_strdup(_("n/a"));
    getMWCFromError(psc, aaaar);
    /* the old statistics show these with a minus sign (a loss); here it is simply the size of the loss */
    rn = fabsf(aaaar[idx][TOTAL][p][NORMALISED]);
    ru = fabsf(aaaar[idx][TOTAL][p][UNNORMALISED]);
    if (ms.nMatchTo)
        return g_strdup_printf("%.2f (%.1f%%)", rn, 100.0f * ru);
    return g_strdup_printf("%.2f", rn);
}

/* Luck rating: twice the z-score of the total luck (the luck of one roll has a spread of about 0.185), so a
 * rating means the same rarity in a short game and in a long match. 0 = average luck, +-5 = very rare. */
static int
RevLuck(const statcontext * psc, int p, double *prating)
{
    int j, n = 0;
    double r;

    for (j = 0; j < N_LUCKS; j++)
        n += psc->anLuck[p][j];
    if (!psc->fDice || n <= 0)
        return FALSE;
    r = 2.0 * (double) psc->arLuck[p][0] / (0.185 * sqrt((double) n));
    *prating = CLAMP(r, -9.9, 9.9);
    return TRUE;
}

static const char *
RevLuckLabel(double r, const char **pcls)
{
    *pcls = r >= 0.5 ? "gr-luck-good" : (r <= -0.5 ? "gr-luck-bad" : "gr-luck-even");
    if (r >= 5.0)
        return _("Extremely lucky");
    if (r >= 3.0)
        return _("Very lucky");
    if (r >= 0.5)
        return _("Lucky");
    if (r > -0.5)
        return _("Average");
    if (r > -3.0)
        return _("Unlucky");
    if (r > -5.0)
        return _("Very unlucky");
    return _("Extremely unlucky");
}

static char *
RevSigned(double r)
{
    if (fabs(r) < 0.05)
        return g_strdup("0.0");
    return g_strdup_printf("%+.1f", r);
}

/* the score shown in the middle: the final score of the match, or the score after the chosen game.
 * *pfDone is TRUE when it is final (match over or game finished), *pWinner is then 0 or 1. */
static void
RevScore(int game, int an[2], int *pfDone, int *pWinner)
{
    *pfDone = FALSE;
    *pWinner = -1;
    an[0] = an[1] = 0;
    if (!game) {
        if (getFinalScore(an)) {
            if (ms.nMatchTo && (an[0] >= ms.nMatchTo || an[1] >= ms.nMatchTo) && an[0] != an[1]) {
                *pfDone = TRUE;
                *pWinner = an[0] > an[1] ? 0 : 1;
            }
        } else {
            an[0] = ms.anScore[0];
            an[1] = ms.anScore[1];
        }
    } else {
        listOLD *plg, *pl = lMatch.plNext;
        const xmovegameinfo *pg;
        int i;

        for (i = 1; i < game && pl->plNext; i++)
            pl = pl->plNext;
        plg = pl->p;
        if (!plg || !plg->plNext || !plg->plNext->p)
            return;
        pg = &((const moverecord *) plg->plNext->p)->g;
        an[0] = pg->anScore[0];
        an[1] = pg->anScore[1];
        if (pg->fWinner != -1) {
            an[pg->fWinner] += pg->nPoints;
            if (ms.nMatchTo && an[pg->fWinner] > ms.nMatchTo)
                an[pg->fWinner] = ms.nMatchTo;
            *pfDone = TRUE;
            *pWinner = pg->fWinner;
        }
    }
}

/* the round picture of a player, with a gold ring around the picture of the winner */
static GtkWidget *
RevPhoto(int p, int fWinner)
{
    int kind = 0;
    GdkPixbuf *pb;
    GtkWidget *img, *box;

    if (ap[p].pt == PLAYER_GNU)
        kind = ap[p].pPersona ? 1 : 2;
    pb = PlayerRoundPicture(ap[p].szName, kind, 92);
    img = pb ? gtk_image_new_from_pixbuf(pb) : gtk_image_new();
    if (pb)
        g_object_unref(pb);
    box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_box_pack_start(GTK_BOX(box), img, FALSE, FALSE, 0);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    RevClass(box, fWinner ? "gr-photo-win" : "gr-photo");
    return box;
}

/* gold round badge with a crown: next to the better PR */
static gboolean
RevCrownDraw(GtkWidget * UNUSED(w), cairo_t * cr, gpointer UNUSED(data))
{
    cairo_arc(cr, 17, 17, 16, 0, 2 * G_PI);
    cairo_set_source_rgb(cr, 0.980, 0.780, 0.459);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.388, 0.220, 0.024);
    cairo_move_to(cr, 8, 23);
    cairo_line_to(cr, 8, 12);
    cairo_line_to(cr, 13, 17);
    cairo_line_to(cr, 17, 9);
    cairo_line_to(cr, 21, 17);
    cairo_line_to(cr, 26, 12);
    cairo_line_to(cr, 26, 23);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_rectangle(cr, 8, 25, 18, 2.5);
    cairo_fill(cr);
    return TRUE;
}

static GtkWidget *
RevCrown(int fShow)
{
    GtkWidget *da = gtk_drawing_area_new();

    gtk_widget_set_size_request(da, 34, 34);
    gtk_widget_set_valign(da, GTK_ALIGN_CENTER);
    if (fShow)
        g_signal_connect(da, "draw", G_CALLBACK(RevCrownDraw), NULL);
    return da;
}

/* split bar: the left part belongs to the first player, the right part to the second one; the better PR gets
 * the bigger part (blue), the other one is grey. data "share" = percent of the first player */
static gboolean
RevBarDraw(GtkWidget * w, cairo_t * cr, gpointer UNUSED(data))
{
    const double width = gtk_widget_get_allocated_width(w), height = gtk_widget_get_allocated_height(w);
    const int share = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "share"));
    const int better = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(w), "better")) - 1;     /* -1 none, 0, 1 */
    const double xs = width * share / 100.0, r = height / 2.0;

    cairo_new_sub_path(cr);
    cairo_arc(cr, width - r, r, r, -G_PI / 2, G_PI / 2);
    cairo_arc(cr, r, r, r, G_PI / 2, 3 * G_PI / 2);
    cairo_close_path(cr);
    cairo_clip(cr);
    if (better == 0)
        cairo_set_source_rgb(cr, 0.216, 0.541, 0.867);
    else
        cairo_set_source_rgb(cr, 0.706, 0.698, 0.663);
    cairo_rectangle(cr, 0, 0, xs, height);
    cairo_fill(cr);
    if (better == 1)
        cairo_set_source_rgb(cr, 0.216, 0.541, 0.867);
    else
        cairo_set_source_rgb(cr, 0.706, 0.698, 0.663);
    cairo_rectangle(cr, xs, 0, width - xs, height);
    cairo_fill(cr);
    return TRUE;
}

/* top row of both windows: a button on the left, the title in the middle, an optional button on the right */
static void
RevHeader(GtkWidget * box, const char *szLeft, GCallback leftFun, const char *szRight, GCallback rightFun)
{
    GtkWidget *hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12), *pw;

    pw = gtk_button_new_with_label(szLeft);
    RevClass(pw, "gr-button");
    g_signal_connect(pw, "clicked", leftFun, NULL);
    gtk_box_pack_start(GTK_BOX(hbox), pw, FALSE, FALSE, 0);

    pw = RevLabel(_("Game Review"), "gr-title", 0.5f);
    gtk_box_pack_start(GTK_BOX(hbox), pw, TRUE, TRUE, 0);

    if (szRight) {
        pw = gtk_button_new_with_label(szRight);
        RevClass(pw, "gr-button-primary");
        g_signal_connect(pw, "clicked", rightFun, NULL);
    } else {
        pw = gtk_label_new("");
        gtk_widget_set_size_request(pw, 110, -1);
    }
    gtk_box_pack_start(GTK_BOX(hbox), pw, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), hbox, FALSE, FALSE, 0);
}
static void
RevSummary(GtkWidget * box, const statcontext * psc)
{
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *grid = gtk_grid_new(), *pw, *hb;
    double adPR[2] = { 0.0, 0.0 };
    int afPR[2], anScore[2], fDone, iWinner, p, iBetter = -1;

    RevScore(nRevGame, anScore, &fDone, &iWinner);
    for (p = 0; p < 2; p++)
        afPR[p] = RevPR(psc, p, 0, &adPR[p]);
    if (afPR[0] && afPR[1] && fabs(adPR[0] - adPR[1]) >= 0.005)
        iBetter = adPR[0] < adPR[1] ? 0 : 1;

    RevClass(card, "gr-card");
    gtk_container_set_border_width(GTK_CONTAINER(card), 24);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);

    /* Winner / Loser, photo, name */
    for (p = 0; p < 2; p++) {
        const int col = p * 2;

        pw = RevLabel(fDone ? (p == iWinner ? _("Winner") : _("Loser")) : "", "gr-tag", 0.5f);
        gtk_widget_set_size_request(pw, -1, 28);
        if (fDone && p == iWinner)
            RevClass(pw, "gr-tag-win");
        gtk_grid_attach(GTK_GRID(grid), pw, col, 0, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), RevPhoto(p, fDone && p == iWinner), col, 1, 1, 1);
        pw = RevLabel(ap[p].szName, "gr-name", 0.5f);
        gtk_widget_set_margin_top(pw, 8);
        gtk_grid_attach(GTK_GRID(grid), pw, col, 2, 1, 1);
    }

    /* score */
    hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_halign(hb, GTK_ALIGN_CENTER);
    {
        char *sz = g_strdup_printf("%d", anScore[0]);

        gtk_box_pack_start(GTK_BOX(hb), RevLabel(sz, "gr-scorebox", 0.5f), FALSE, FALSE, 0);
        g_free(sz);
        gtk_box_pack_start(GTK_BOX(hb), RevLabel("-", "gr-scoredash", 0.5f), FALSE, FALSE, 0);
        sz = g_strdup_printf("%d", anScore[1]);
        gtk_box_pack_start(GTK_BOX(hb), RevLabel(sz, "gr-scorebox", 0.5f), FALSE, FALSE, 0);
        g_free(sz);
    }
    gtk_grid_attach(GTK_GRID(grid), hb, 1, 1, 1, 1);

    /* Playing level */
    pw = gtk_label_new("");
    gtk_widget_set_size_request(pw, -1, 28);
    gtk_grid_attach(GTK_GRID(grid), pw, 0, 3, 3, 1);
    for (p = 0; p < 2; p++) {
        pw = RevLabel(afPR[p] ? PRLevelName((float) adPR[p]) : _("n/a"), "gr-level", 0.5f);
        gtk_widget_set_halign(pw, GTK_ALIGN_CENTER);
        gtk_grid_attach(GTK_GRID(grid), pw, p * 2, 4, 1, 1);
    }
    gtk_grid_attach(GTK_GRID(grid), RevLabel(_("Playing level"), "gr-rowlabel", 0.5f), 1, 4, 1, 1);

    /* PR: number (with the crown next to the better one), the long bar in the middle */
    pw = gtk_label_new("");
    gtk_widget_set_size_request(pw, -1, 38);
    gtk_grid_attach(GTK_GRID(grid), pw, 0, 5, 3, 1);
    for (p = 0; p < 2; p++) {
        char *sz = afPR[p] ? g_strdup_printf("%.2f", adPR[p]) : g_strdup(_("n/a"));

        hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_halign(hb, GTK_ALIGN_CENTER);
        gtk_box_pack_start(GTK_BOX(hb), RevCrown(p == iBetter), FALSE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), RevLabel(sz, "gr-pr", 0.5f), FALSE, FALSE, 0);
        /* an empty slot as wide as the crown on the other side keeps the number centred under the level */
        gtk_box_pack_start(GTK_BOX(hb), RevCrown(FALSE), FALSE, FALSE, 0);
        g_free(sz);
        gtk_grid_attach(GTK_GRID(grid), hb, p * 2, 6, 1, 1);
    }
    hb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_valign(hb, GTK_ALIGN_CENTER);
    gtk_box_pack_start(GTK_BOX(hb), RevLabel(_("PR"), "gr-rowlabel", 0.5f), FALSE, FALSE, 0);
    if (iBetter >= 0) {
        pw = gtk_drawing_area_new();
        gtk_widget_set_size_request(pw, -1, 14);
        g_object_set_data(G_OBJECT(pw), "share", GINT_TO_POINTER((int) (0.5 + 100.0 * adPR[1] / (adPR[0] + adPR[1]))));
        g_object_set_data(G_OBJECT(pw), "better", GINT_TO_POINTER(iBetter + 1));
        g_signal_connect(pw, "draw", G_CALLBACK(RevBarDraw), NULL);
        gtk_box_pack_start(GTK_BOX(hb), pw, FALSE, FALSE, 0);
    }
    gtk_grid_attach(GTK_GRID(grid), hb, 1, 6, 1, 1);

    /* Luck: a coloured pill with the rating and its word for each player (only when the luck was analysed) */
    {
        double adLuck[2];
        int afLuck[2];

        for (p = 0; p < 2; p++)
            afLuck[p] = RevLuck(psc, p, &adLuck[p]);
        if (afLuck[0] || afLuck[1]) {
            pw = gtk_label_new("");
            gtk_widget_set_size_request(pw, -1, 60);
            gtk_grid_attach(GTK_GRID(grid), pw, 0, 7, 3, 1);
            for (p = 0; p < 2; p++) {
                const char *cls = "gr-luck-even";
                char *sz;

                if (afLuck[p]) {
                    char *num = RevSigned(adLuck[p]);

                    sz = g_strdup_printf("%s  %s", num, RevLuckLabel(adLuck[p], &cls));
                    g_free(num);
                } else
                    sz = g_strdup(_("n/a"));
                pw = RevLabel(sz, "gr-level", 0.5f);
                g_free(sz);
                RevClass(pw, cls);
                gtk_widget_set_halign(pw, GTK_ALIGN_CENTER);
                gtk_grid_attach(GTK_GRID(grid), pw, p * 2, 8, 1, 1);
            }
            gtk_grid_attach(GTK_GRID(grid), RevLabel(_("Luck"), "gr-rowlabel", 0.5f), 1, 8, 1, 1);
        }
    }

    gtk_box_pack_start(GTK_BOX(card), grid, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), card, TRUE, TRUE, 8);
}

static gboolean
RevMarkDraw(GtkWidget * pw, cairo_t * cr, gpointer UNUSED(p))
{
    GTKRatingMarkDraw(cr, 10, 10, 10, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(pw), "rating-mark")));
    return TRUE;
}

/* one row of a detail page: label (with a coloured dot), two values */
#define REV_ROW_PILL 1          /* value is shown as a pill (playing level) */
#define REV_ROW_BIG  2          /* value is shown big (PR) */
#define REV_ROW_LINE 4          /* table lines: above the row and between the two value columns */

static void
RevDetailRow(GtkWidget * grid, int row, const char *label, const char *szDot, const char *s0, const char *s1, int nStyle)
{
    GtkWidget *pw = gtk_label_new(NULL);
    const int fPill = nStyle & REV_ROW_PILL;
    int p;

    GtkWidget *first = pw;      /* what goes into the first column */

    gtk_label_set_text(GTK_LABEL(pw), label);
    gtk_label_set_xalign(GTK_LABEL(pw), 0.0f);
    if (szDot) {
        /* a marker slot of a fixed width, then the name: so every name starts at the same place, whether the
         * marker is a dot (mistakes) or a badge "!" / "!!" (great / brilliant moves, as in the move list) */
        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget *slot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        GtkWidget *mk = gtk_label_new(NULL);

        if (!strncmp(szDot, "mark:", 5)) {
            /* a round rating mark, as in the move list */
            gtk_widget_destroy(mk);
            mk = gtk_drawing_area_new();
            gtk_widget_set_size_request(mk, 20, 20);
            g_object_set_data(G_OBJECT(mk), "rating-mark", GINT_TO_POINTER(atoi(szDot + 5)));
            g_signal_connect(mk, "draw", G_CALLBACK(RevMarkDraw), NULL);
        } else {
            char *m = g_markup_printf_escaped("<span foreground=\"%s\" size=\"x-large\">\342\227\217</span>", szDot);

            gtk_label_set_markup(GTK_LABEL(mk), m);
            g_free(m);
        }
        RevClass(mk, "gr-marker");
        gtk_widget_set_halign(mk, GTK_ALIGN_CENTER);
        gtk_widget_set_size_request(slot, 36, -1);
        gtk_widget_set_margin_start(slot, 16);
        gtk_widget_set_hexpand(slot, FALSE);
        gtk_box_pack_start(GTK_BOX(slot), mk, TRUE, FALSE, 0);
        gtk_box_pack_start(GTK_BOX(hb), slot, FALSE, FALSE, 0);
        gtk_widget_set_margin_start(pw, 6);
        gtk_widget_set_halign(pw, GTK_ALIGN_START);
        RevClass(pw, "gr-detail-name");
        gtk_box_pack_start(GTK_BOX(hb), pw, FALSE, FALSE, 0);
        first = hb;
    } else
        RevClass(pw, "gr-detail-label");
    if (nStyle & REV_ROW_BIG)
        RevClass(pw, "gr-detail-label-big");    /* the label is as big as its values */
    else if (fPill)
        RevClass(pw, "gr-detail-label-pill");
    if (nStyle & REV_ROW_LINE)
        RevClass(first, "gr-line");
    else {
        gtk_widget_set_margin_top(first, 10);
        gtk_widget_set_margin_bottom(first, 10);
    }
    gtk_grid_attach(GTK_GRID(grid), first, 0, row, 1, 1);
    for (p = 0; p < 2; p++) {
        pw = RevLabel(p ? s1 : s0, fPill ? "gr-level" : ((nStyle & REV_ROW_BIG) ? "gr-detail-big" : "gr-detail-value"),
                      0.5f);
        gtk_widget_set_halign(pw, fPill ? GTK_ALIGN_CENTER : GTK_ALIGN_FILL);
        if (fPill && (nStyle & REV_ROW_LINE)) {
            /* the pill sits in a cell of its own, so that the table lines run behind it */
            GtkWidget *cell = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

            RevClass(cell, "gr-line");
            RevClass(cell, "gr-line-v");
            gtk_box_pack_start(GTK_BOX(cell), pw, TRUE, FALSE, 0);
            pw = cell;
        } else if (nStyle & REV_ROW_LINE) {
            RevClass(pw, "gr-line");
            RevClass(pw, "gr-line-v");
        } else if (!fPill) {
            gtk_widget_set_margin_top(pw, 10);
            gtk_widget_set_margin_bottom(pw, 10);
        } else {
            gtk_widget_set_margin_top(pw, 6);
            gtk_widget_set_margin_bottom(pw, 6);
        }
        gtk_grid_attach(GTK_GRID(grid), pw, 1 + p, row, 1, 1);
    }
}

static void
RevDetailCount(GtkWidget * grid, int row, const char *label, const char *szDot, int fHave, int n0, int n1)
{
    char *s0 = fHave ? g_strdup_printf("%d", n0) : g_strdup(_("n/a"));
    char *s1 = fHave ? g_strdup_printf("%d", n1) : g_strdup(_("n/a"));

    RevDetailRow(grid, row, label, szDot, s0, s1, REV_ROW_LINE);
    g_free(s0);
    g_free(s1);
}

static void
RevDetails(GtkWidget * box, const statcontext * psc)
{
    static const char *const aszTab[4] = { N_("Overall"), N_("Checker play"), N_("Cube play"), N_("Luck") };
    GtkWidget *tabs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    GtkWidget *grid = gtk_grid_new(), *pw;
    int i, p, row = 0;
    const int fMoves = psc->fMoves, fCube = psc->fCube;

    for (i = 0; i < 4; i++) {
        pw = gtk_button_new_with_label(gettext(aszTab[i]));
        RevClass(pw, "gr-tab");
        if (i == nRevPage)
            RevClass(pw, "gr-tab-on");
        g_signal_connect(pw, "clicked", G_CALLBACK(RevShowPage), GINT_TO_POINTER(i));
        gtk_box_pack_start(GTK_BOX(tabs), pw, FALSE, FALSE, 0);
    }
    gtk_widget_set_margin_top(tabs, 4);
    gtk_box_pack_start(GTK_BOX(box), tabs, FALSE, FALSE, 4);

    RevClass(card, "gr-card");
    gtk_container_set_border_width(GTK_CONTAINER(card), 22);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 0);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), FALSE);

    /* column heads */
    pw = gtk_label_new("");
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_grid_attach(GTK_GRID(grid), pw, 0, row, 1, 1);
    for (p = 0; p < 2; p++) {
        pw = RevLabel(ap[p].szName, "gr-detail-head", 0.5f);
        gtk_widget_set_size_request(pw, 210, -1);
        gtk_grid_attach(GTK_GRID(grid), pw, 1 + p, row, 1, 1);
    }
    row++;

    if (nRevPage <= 2) {
        const int what = nRevPage;      /* 0 overall, 1 checker play, 2 cube play */
        double adPR[2];
        int afPR[2];
        char *s0, *s1;
        const int fHave = what == 0 ? (fMoves || fCube) : (what == 1 ? fMoves : fCube);
        int n[2][3], ng[2][2];

        for (p = 0; p < 2; p++) {
            int k;

            afPR[p] = RevPR(psc, p, what, &adPR[p]);
            for (k = 0; k < 3; k++) {
                const int sk = k == 0 ? SKILL_DOUBTFUL : (k == 1 ? SKILL_BAD : SKILL_VERYBAD);

                n[p][k] = (what != 2 ? psc->anMoves[p][sk] : 0) + (what != 1 ? psc->anCubeSkill[p][sk] : 0);
            }
            ng[p][0] = psc->anGood[p][0];
            ng[p][1] = psc->anGood[p][1];
        }

        /* cube tab: cube analysis exists but this player had no counted cube decision -> PR 0.00 */
        if (what == 2 && fCube) {
            for (p = 0; p < 2; p++)
                if (!afPR[p]) {
                    afPR[p] = TRUE;
                    adPR[p] = 0.0;
                }
        }
        s0 = afPR[0] ? g_strdup_printf("%.2f", adPR[0]) : g_strdup(_("n/a"));
        s1 = afPR[1] ? g_strdup_printf("%.2f", adPR[1]) : g_strdup(_("n/a"));
        RevDetailRow(grid, row++, _("PR"), NULL, s0, s1, REV_ROW_BIG);
        g_free(s0);
        g_free(s1);
        RevDetailCount(grid, row++, _("Minor mistake"), "mark:4", fHave, n[0][0], n[1][0]);
        RevDetailCount(grid, row++, _("Mistake"), "mark:5", fHave, n[0][1], n[1][1]);
        RevDetailCount(grid, row++, _("Blunder"), "mark:6", fHave, n[0][2], n[1][2]);
        if (what == 0) {
            RevDetailCount(grid, row++, _("Great moves"), "mark:2", fMoves, ng[0][0], ng[1][0]);
            RevDetailCount(grid, row++, _("Brilliant moves"), "mark:3", fMoves, ng[0][1], ng[1][1]);
        }
        s0 = RevEquityLoss(psc, 0, what);
        s1 = RevEquityLoss(psc, 1, what);
        RevDetailRow(grid, row++, _("Equity loss"), NULL, s0, s1, REV_ROW_LINE);
        g_free(s0);
        g_free(s1);
        RevDetailRow(grid, row++, _("Playing level"), NULL,
                     afPR[0] ? PRLevelName((float) adPR[0]) : _("n/a"),
                     afPR[1] ? PRLevelName((float) adPR[1]) : _("n/a"), REV_ROW_PILL | REV_ROW_LINE);
    } else {
        double ar[2];
        int af[2];
        char *s0, *s1;

        for (p = 0; p < 2; p++)
            af[p] = RevLuck(psc, p, &ar[p]);
        /* the luck rating: number and words */
        for (p = 0; p < 2; p++) {
            const char *cls = "gr-luck-even";
            char *sz = af[p] ? RevSigned(ar[p]) : g_strdup(_("n/a"));
            GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);

            if (af[p]) {
                const char *words = RevLuckLabel(ar[p], &cls);

                pw = RevLabel(sz, "gr-luck-num", 0.5f);
                RevClass(pw, cls);
                gtk_box_pack_start(GTK_BOX(vb), pw, FALSE, FALSE, 0);
                pw = RevLabel(words, "gr-detail-value", 0.5f);
                RevClass(pw, cls);
                gtk_box_pack_start(GTK_BOX(vb), pw, FALSE, FALSE, 0);
            } else
                gtk_box_pack_start(GTK_BOX(vb), RevLabel(sz, "gr-detail-value", 0.5f), FALSE, FALSE, 0);
            g_free(sz);
            gtk_grid_attach(GTK_GRID(grid), vb, 1 + p, row, 1, 1);
        }
        pw = RevLabel(_("Luck rating"), "gr-detail-label", 0.0f);
        RevClass(pw, "gr-detail-label-big");
        gtk_grid_attach(GTK_GRID(grid), pw, 0, row, 1, 1);
        row++;
        (void) s0;
        (void) s1;
        RevDetailCount(grid, row++, _("Very lucky rolls"), "#27701B", psc->fDice, psc->anLuck[0][LUCK_VERYGOOD],
                       psc->anLuck[1][LUCK_VERYGOOD]);
        RevDetailCount(grid, row++, _("Lucky rolls"), "#639922", psc->fDice, psc->anLuck[0][LUCK_GOOD],
                       psc->anLuck[1][LUCK_GOOD]);
        RevDetailCount(grid, row++, _("Unlucky rolls"), "#F0997B", psc->fDice, psc->anLuck[0][LUCK_BAD],
                       psc->anLuck[1][LUCK_BAD]);
        RevDetailCount(grid, row++, _("Very unlucky rolls"), "#E24B4A", psc->fDice, psc->anLuck[0][LUCK_VERYBAD],
                       psc->anLuck[1][LUCK_VERYBAD]);
    }

    gtk_box_pack_start(GTK_BOX(card), grid, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), card, FALSE, FALSE, 8);
}

/* rebuild whichever window is on top: the details window while it is open, else the summary */
static void
RevRebuild(void)
{
    GList *children, *pl;
    const statcontext *psc = GetStatContext(nRevGame);
    GtkWidget *box = pwDetDlg ? pwDetBox : pwRevBox;

    children = gtk_container_get_children(GTK_CONTAINER(box));
    for (pl = children; pl; pl = pl->next)
        gtk_widget_destroy(GTK_WIDGET(pl->data));
    g_list_free(children);

    if (pwDetDlg) {
        RevHeader(box, _("Back to summary"), G_CALLBACK(RevCloseDetails), NULL, NULL);
        RevDetails(box, psc);
    } else {
        RevHeader(box, _("Back to board"), G_CALLBACK(RevBack), _("Details"), G_CALLBACK(RevOpenDetails));
        RevSummary(box, psc);
    }
    RevStepper(box);
    gtk_widget_show_all(box);
}

static void
RevDestroyed(GtkWidget * UNUSED(w), gpointer UNUSED(data))
{
    pwRevDlg = NULL;
    pwRevBox = NULL;
}

static void
RevDetDestroyed(GtkWidget * UNUSED(w), gpointer UNUSED(data))
{
    pwDetDlg = NULL;
    pwDetBox = NULL;
}

/* the Details button: the four detail pages in a window of their own, on top of the summary */
static void
RevOpenDetails(GtkWidget * UNUSED(pw), gpointer UNUSED(data))
{
    if (pwDetDlg || !pwRevDlg)
        return;
    nRevPage = 0;
    pwDetDlg = GTKCreateDialog(_("Game Review"), DT_CUSTOM, pwRevDlg,
                               DIALOG_FLAG_MODAL | DIALOG_FLAG_NOOK | DIALOG_FLAG_MINMAXBUTTONS, NULL, NULL);
    RevClass(pwDetDlg, "gr-dialog");
    g_signal_connect(pwDetDlg, "destroy", G_CALLBACK(RevDetDestroyed), NULL);
    pwDetBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(pwDetBox), 20);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDetDlg, DA_MAIN)), pwDetBox);
    gtk_widget_set_hexpand(pwDetBox, TRUE);
    gtk_window_set_default_size(GTK_WINDOW(pwDetDlg), 960, 760);

    RevRebuild();
    GTKRunDialog(pwDetDlg);
    /* back on the summary: show the game that was chosen in the details window */
    RevSchedule();
}

/* Game Review: game = 0 for the whole match, or the number of the game (1...) */
extern void
GTKDumpStatcontext(int game)
{
    if (g_getenv("GNUBG_OLD_STATS")) {
        GTKDumpStatcontextOld(game);
        return;
    }

    updateStatisticsMatch(&lMatch);

    nRevGame = game;
    nRevPage = 0;
    pwRevDlg = GTKCreateDialog(_("Game Review"), DT_CUSTOM, NULL,
                               DIALOG_FLAG_MODAL | DIALOG_FLAG_NOOK | DIALOG_FLAG_MINMAXBUTTONS, NULL, NULL);
    RevClass(pwRevDlg, "gr-dialog");
    g_signal_connect(pwRevDlg, "destroy", G_CALLBACK(RevDestroyed), NULL);

    pwRevBox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(pwRevBox), 20);
    gtk_container_add(GTK_CONTAINER(DialogArea(pwRevDlg, DA_MAIN)), pwRevBox);
    gtk_widget_set_hexpand(pwRevBox, TRUE);
    gtk_window_set_default_size(GTK_WINDOW(pwRevDlg), 960, 720);

    RevRebuild();
    GTKRunDialog(pwRevDlg);
}

extern int
GTKGetMove(int anMove[8])
{

    BoardData *bd = BOARD(pwBoard)->board_data;

    if (!bd->valid_move)
        return 0;

    memcpy(anMove, bd->valid_move->anMove, 8 * sizeof(int));

    return 1;

}

static void
UpdateMatchinfo(const char *pch, const char *szParam, char **ppch)
{

    char *szCommand;
    const char *pchOld = *ppch ? *ppch : "";

    if (!strcmp(pch, pchOld))
        /* no change */
        return;

    szCommand = g_strdup_printf("set matchinfo %s %s", szParam, pch);
    UserCommand(szCommand);
    g_free(szCommand);
}

/* Variables for match info dialog */
static GtkWidget *apwRating[2], *pwDate, *pwEvent, *pwRound, *pwPlace, *pwAnnotator;
static GtkTextBuffer *txtComment;

static void
MatchInfoOK(GtkWidget * pw, int *UNUSED(pf))
{
    GtkTextIter begin, end;
    unsigned int nYear, nMonth, nDay;
    char *pch;

    outputpostpone();

    UpdateMatchinfo(gtk_entry_get_text(GTK_ENTRY(apwRating[0])), "rating 0", &mi.pchRating[0]);
    UpdateMatchinfo(gtk_entry_get_text(GTK_ENTRY(apwRating[1])), "rating 1", &mi.pchRating[1]);

    gtk_calendar_get_date(GTK_CALENDAR(pwDate), &nYear, &nMonth, &nDay);
    nMonth++;
    if (mi.nYear && !nDay)
        UserCommand("set matchinfo date");
    else if (nDay && (!mi.nYear || mi.nYear != nYear || mi.nMonth != nMonth || mi.nDay != nDay)) {
        char sz[64];
        sprintf(sz, "set matchinfo date %04u-%02u-%02u", nYear, nMonth, nDay);
        UserCommand(sz);
    }

    UpdateMatchinfo(gtk_entry_get_text(GTK_ENTRY(pwEvent)), "event", &mi.pchEvent);
    UpdateMatchinfo(gtk_entry_get_text(GTK_ENTRY(pwRound)), "round", &mi.pchRound);
    UpdateMatchinfo(gtk_entry_get_text(GTK_ENTRY(pwPlace)), "place", &mi.pchPlace);
    UpdateMatchinfo(gtk_entry_get_text(GTK_ENTRY(pwAnnotator)), "annotator", &mi.pchAnnotator);

    gtk_text_buffer_get_bounds(txtComment, &begin, &end);
    pch = gtk_text_buffer_get_text(txtComment, &begin, &end, FALSE);
    UpdateMatchinfo(pch, "comment", &mi.pchComment);
    g_free(pch);

    outputresume();

    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
}

static void
AddToTable(GtkWidget * pwTable, char *str, int x, int y)
{
    GtkWidget *pw = gtk_label_new(str);
    /* Right align */
#if GTK_CHECK_VERSION(3,0,0)
    gtk_widget_set_halign(pw, GTK_ALIGN_END);
    gtk_widget_set_valign(pw, GTK_ALIGN_CENTER);
    gtk_grid_attach(GTK_GRID(pwTable), pw, x, y, 1, 1);
    gtk_widget_set_hexpand(pw, TRUE);
    gtk_widget_set_vexpand(pw, TRUE);
#else
    gtk_misc_set_alignment(GTK_MISC(pw), 1.0, 0.5);
    gtk_table_attach(GTK_TABLE(pwTable), pw, x, x + 1, y, y + 1, GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 0);
#endif
}

extern void
GTKMatchInfo(void)
{
    int fOK = FALSE;
    GtkWidget *pwDialog, *pwScrolled, *pwComment;
    GtkWidget *pwTable;
    char sz[128];

    pwDialog = GTKCreateDialog(_("SHARK - Match information"),
                               DT_QUESTION, NULL, DIALOG_FLAG_MODAL, G_CALLBACK(MatchInfoOK), &fOK);
#if GTK_CHECK_VERSION(3,0,0)
    pwTable = gtk_grid_new();
#else
    pwTable = gtk_table_new(3, 7, FALSE);
#endif
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwTable);

    sprintf(sz, _("%s's rating:"), ap[0].szName);
    AddToTable(pwTable, sz, 0, 0);

    sprintf(sz, _("%s's rating:"), ap[1].szName);
    AddToTable(pwTable, sz, 0, 1);

    AddToTable(pwTable, _("Date:"), 0, 2);
    AddToTable(pwTable, _("Event:"), 0, 3);
    AddToTable(pwTable, _("Round:"), 0, 4);
    AddToTable(pwTable, _("Place:"), 0, 5);
    AddToTable(pwTable, _("Annotator:"), 0, 6);

    sprintf(sz, "%-78s", _("Comments:"));
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), gtk_label_new(sz), 2, 0, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), gtk_label_new(sz), 2, 3, 0, 1);
#endif

    apwRating[0] = gtk_entry_new();
    if (mi.pchRating[0])
        gtk_entry_set_text(GTK_ENTRY(apwRating[0]), mi.pchRating[0]);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), apwRating[0], 1, 0, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), apwRating[0], 1, 2, 0, 1);
#endif

    apwRating[1] = gtk_entry_new();
    if (mi.pchRating[1])
        gtk_entry_set_text(GTK_ENTRY(apwRating[1]), mi.pchRating[1]);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), apwRating[1], 1, 1, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), apwRating[1], 1, 2, 1, 2);
#endif

    pwDate = gtk_calendar_new();
    if (mi.nYear) {
        gtk_calendar_select_month(GTK_CALENDAR(pwDate), mi.nMonth - 1, mi.nYear);
        gtk_calendar_select_day(GTK_CALENDAR(pwDate), mi.nDay);
    } else
        gtk_calendar_select_day(GTK_CALENDAR(pwDate), 0);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), pwDate, 1, 2, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), pwDate, 1, 2, 2, 3);
#endif

    pwEvent = gtk_entry_new();
    if (mi.pchEvent)
        gtk_entry_set_text(GTK_ENTRY(pwEvent), mi.pchEvent);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), pwEvent, 1, 3, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), pwEvent, 1, 2, 3, 4);
#endif

    pwRound = gtk_entry_new();
    if (mi.pchRound)
        gtk_entry_set_text(GTK_ENTRY(pwRound), mi.pchRound);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), pwRound, 1, 4, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), pwRound, 1, 2, 4, 5);
#endif

    pwPlace = gtk_entry_new();
    if (mi.pchPlace)
        gtk_entry_set_text(GTK_ENTRY(pwPlace), mi.pchPlace);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), pwPlace, 1, 5, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), pwPlace, 1, 2, 5, 6);
#endif

    pwAnnotator = gtk_entry_new();
    if (mi.pchAnnotator)
        gtk_entry_set_text(GTK_ENTRY(pwAnnotator), mi.pchAnnotator);
#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), pwAnnotator, 1, 6, 1, 1);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), pwAnnotator, 1, 2, 6, 7);
#endif

    pwComment = gtk_text_view_new();
    txtComment = gtk_text_view_get_buffer(GTK_TEXT_VIEW(pwComment));
    if (mi.pchComment) {
        gtk_text_buffer_set_text(txtComment, mi.pchComment, -1);
    }
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(pwComment), GTK_WRAP_WORD);

    pwScrolled = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pwScrolled), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_container_add(GTK_CONTAINER(pwScrolled), pwComment);

#if GTK_CHECK_VERSION(3,0,0)
    gtk_grid_attach(GTK_GRID(pwTable), pwScrolled, 2, 1, 1, 6);
#else
    gtk_table_attach_defaults(GTK_TABLE(pwTable), pwScrolled, 2, 3, 1, 7);
#endif

    GTKRunDialog(pwDialog);
}

static void
CalibrationOK(GtkWidget * pw, GtkWidget * ppw)
{
    GtkAdjustment *padj = gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(ppw));

    if (gtk_widget_is_sensitive(ppw)) {
        if (gtk_adjustment_get_value(padj) != (gdouble) rEvalsPerSec) {
            char sz[128];

            sprintf(sz, "set calibration %.0f", gtk_adjustment_get_value(padj));
            UserCommand(sz);
        }
    } else if (rEvalsPerSec > 0)
        UserCommand("set calibration");

    UserCommand("save settings");
    gtk_widget_destroy(gtk_widget_get_toplevel(pw));
    gtk_main_quit();
}

static void
CalibrationEnable(GtkWidget * pw, GtkWidget * pwspin)
{
    gtk_widget_set_sensitive(pwspin, gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(pw)));
}

static void
CalibrationGo(GtkWidget * pw, GtkWidget * apw[2])
{
    GTKSetCurrentParent(pw);
    /* a fixed number of rounds (a few seconds): the measurement ends by itself; the old open-ended run could
     * not be stopped from the progress window in this build */
    UserCommand("calibrate 3000");

    MT_SafeSet(&fInterrupt, FALSE);

    if (rEvalsPerSec > 0) {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(apw[0]), TRUE);
        gtk_adjustment_set_value(gtk_spin_button_get_adjustment(GTK_SPIN_BUTTON(apw[1])), rEvalsPerSec);
    }
}

extern void
GTKShowCalibration(void)
{
    GtkAdjustment *padj;
    GtkWidget *pwDialog, *pwvbox, *pwhbox, *pwenable, *pwspin, *pwbutton, *apw[2];

    padj = GTK_ADJUSTMENT(gtk_adjustment_new(rEvalsPerSec > 0 ? rEvalsPerSec : 10000, 2, G_MAXFLOAT, 100, 1000, 0));
    pwspin = gtk_spin_button_new(padj, 100, 0);
    /* modal: it is opened from the (modal) Settings window, which would not pass any click on to a window that is not */
    pwDialog = GTKCreateDialog(_("SHARK - Speed estimate"), DT_INFO,
                               NULL, DIALOG_FLAG_MODAL, G_CALLBACK(CalibrationOK), pwspin);
#if GTK_CHECK_VERSION(3,0,0)
    pwvbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
#else
    pwvbox = gtk_vbox_new(FALSE, 8);
#endif
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwvbox);
    gtk_container_set_border_width(GTK_CONTAINER(pwvbox), 8);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwhbox = gtk_hbox_new(FALSE, 8);
#endif
    gtk_container_add(GTK_CONTAINER(pwvbox), pwhbox);
    gtk_container_add(GTK_CONTAINER(pwhbox), pwenable = gtk_check_button_new_with_label(_("Speed recorded:")));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(pwenable), rEvalsPerSec > 0);

    gtk_container_add(GTK_CONTAINER(pwhbox), pwspin);
    gtk_widget_set_sensitive(pwspin, rEvalsPerSec > 0);

    gtk_container_add(GTK_CONTAINER(pwhbox), gtk_label_new(_("static evaluations/second")));

    gtk_container_add(GTK_CONTAINER(pwvbox), pwbutton = gtk_button_new_with_label(_("Calibrate")));
    gtk_widget_set_tooltip_text(pwbutton, _("Estimate speed, in 0-ply evaluations/second"));
    {
        GtkWidget *pwNote = gtk_label_new(_("Measures how many positions per second this computer can evaluate "
                                            "(0-ply). The number is only for information."));

        gtk_label_set_line_wrap(GTK_LABEL(pwNote), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(pwNote), 48);
        gtk_label_set_xalign(GTK_LABEL(pwNote), 0.0f);
        gtk_container_add(GTK_CONTAINER(pwvbox), pwNote);
    }
    apw[0] = pwenable;
    apw[1] = pwspin;
    g_signal_connect(G_OBJECT(pwbutton), "clicked", G_CALLBACK(CalibrationGo), apw);

    g_signal_connect(G_OBJECT(pwenable), "toggled", G_CALLBACK(CalibrationEnable), pwspin);

    GTKRunDialog(pwDialog);
}

static gboolean
CalibrationCancel(GObject * UNUSED(po), gpointer UNUSED(p))
{
    MT_SafeSet(&fInterrupt, TRUE);

    return TRUE;
}

extern void *
GTKCalibrationStart(void)
{

    GtkWidget *pwDialog, *pwhbox, *pwResult;

    pwDialog = GTKCreateDialog(_("SHARK - Calibration"), DT_INFO,
                               NULL, DIALOG_FLAG_MODAL | DIALOG_FLAG_NOTIDY, G_CALLBACK(CalibrationCancel), NULL);
#if GTK_CHECK_VERSION(3,0,0)
    pwhbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
#else
    pwhbox = gtk_hbox_new(FALSE, 8);
#endif
    gtk_container_add(GTK_CONTAINER(DialogArea(pwDialog, DA_MAIN)), pwhbox);
    gtk_container_set_border_width(GTK_CONTAINER(pwhbox), 8);
    gtk_container_add(GTK_CONTAINER(pwhbox), gtk_label_new(_("Calibrating:")));
    gtk_container_add(GTK_CONTAINER(pwhbox), pwResult = gtk_label_new(_("       (n/a)       ")));
    gtk_container_add(GTK_CONTAINER(pwhbox), gtk_label_new(_("static evaluations/second")));

    pwOldGrab = pwGrab;
    pwGrab = pwDialog;

    g_signal_connect(G_OBJECT(pwDialog), "delete_event", G_CALLBACK(CalibrationCancel), NULL);

    gtk_widget_show_all(pwDialog);

    ProcessEvents();

    g_object_ref(G_OBJECT(pwResult));

    return pwResult;
}

extern void
GTKCalibrationUpdate(void *context, float rEvalsPerSec)
{

    gchar sz[32];

    sprintf(sz, "%.0f", rEvalsPerSec);
    gtk_label_set_text(GTK_LABEL(context), sz);

    ProcessEvents();
}

extern void
GTKCalibrationEnd(void *context)
{

    g_object_unref(G_OBJECT(context));

    gtk_widget_destroy(gtk_widget_get_toplevel(GTK_WIDGET(context)));

    pwGrab = pwOldGrab;
}

/* Resign (Shark rules): the toolbar button opens a small menu under the pointer with two entries - the
 * resignation that fits the position (game / gammon / backgammon, by the classic rule: see ResignTypeNow in
 * play.c) and "Resign match". Clicking an entry resigns at once; there is no offer to accept or decline. */
static void
ResignMenuActivate(GtkWidget * UNUSED(pw), gpointer data)
{
    ResignNow(GPOINTER_TO_INT(data));
}

static GtkWidget *pwResignMenu = NULL;

extern void
GTKResign(gpointer UNUSED(p), guint UNUSED(n), GtkWidget * UNUSED(pw))
{
    static const char *const aszKind[3] = { N_("Resign game"), N_("Resign gammon"), N_("Resign backgammon") };
    GtkWidget *item;
    int nType = ResignTypeNow();
    int nPoints = ms.nCube * nType;
    gchar *sz;

    if (pwResignMenu)
        gtk_widget_destroy(pwResignMenu);
    pwResignMenu = gtk_menu_new();

    sz = g_strdup_printf(ngettext("%s (%d point)", "%s (%d points)", nPoints), gettext(aszKind[nType - 1]), nPoints);
    item = gtk_menu_item_new_with_label(sz);
    g_free(sz);
    g_signal_connect(item, "activate", G_CALLBACK(ResignMenuActivate), GINT_TO_POINTER(FALSE));
    gtk_menu_shell_append(GTK_MENU_SHELL(pwResignMenu), item);

    gtk_menu_shell_append(GTK_MENU_SHELL(pwResignMenu), gtk_separator_menu_item_new());

    item = gtk_menu_item_new_with_label(_("Resign match"));
    g_signal_connect(item, "activate", G_CALLBACK(ResignMenuActivate), GINT_TO_POINTER(TRUE));
    gtk_menu_shell_append(GTK_MENU_SHELL(pwResignMenu), item);

    gtk_widget_show_all(pwResignMenu);
#if GTK_CHECK_VERSION(3,22,0)
    gtk_menu_popup_at_pointer(GTK_MENU(pwResignMenu), NULL);
#else
    gtk_menu_popup(GTK_MENU(pwResignMenu), NULL, NULL, NULL, NULL, 0, gtk_get_current_event_time());
#endif
}
extern void
MoveListDestroy(void)
{
    if (pwMoveAnalysis) {
        gtk_widget_destroy(pwMoveAnalysis);
        pwMoveAnalysis = NULL;
    }
}

#if defined(USE_BOARD3D)
extern gboolean
display_is_3d(const renderdata* prd)
{
    g_assert(prd->fDisplayType == DT_2D || (prd->fDisplayType == DT_3D && widget3dValid));
    return (prd->fDisplayType == DT_3D);
}

extern gboolean
display_is_2d(const renderdata* prd)
{
    displaytype fdt = prd->fDisplayType;
    g_assert(fdt == DT_2D || fdt == DT_3D);
    return (fdt == DT_2D ? TRUE : FALSE);
}
#endif

extern gchar*
underscore_escape(const gchar *src)
{
    static gchar escaped[MAX_NAME_LEN * 2];
    gchar *dest;

    dest = escaped;
    while ((*dest++ = *src++) != '\0') {
        if (*(src-1) == '_') {
            *dest++ = '_'; /* replace _ by __ */
        }
    }

    return escaped;
}
