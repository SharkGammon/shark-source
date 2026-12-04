/*
 * Copyright (C) 2000-2003 Gary Wong <gtw@gnu.org>
 * Copyright (C) 2001-2025 the AUTHORS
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

#ifndef GTKGAME_H
#define GTKGAME_H

#include <gtk/gtk.h>
#include "backgammon.h"
#include "gtkwindows.h"
#include "gtkpanels.h"
#include "gtkchequer.h"

#define TOOLBAR_ACTION_OFFSET 10000

#if !GTK_CHECK_VERSION(4,0,0)
extern GtkUIManager *puim;
#endif

#if GTK_CHECK_VERSION(4,0,0)
extern GdkRGBA wlCol;
#else
extern GdkColor wlCol;
extern GtkAccelGroup *pagMain;
#endif

/* Round rating marks (chess.com style) used everywhere: move list, analysis card, candidate table, cube card, game
 * report.  mark: 0 plain move (small grey dot), 1 best (white star), 2 great "!", 3 brilliant "!!", 4 minor mistake "?!",
 * 5 mistake "?", 6 blunder "??".  One colour table, so every place shows the same colours. */
extern void GTKRatingMarkDraw(cairo_t * cr, double cx, double cy, double r, int mark);
extern const char *GTKRatingMarkColour(int mark);

extern GtkWidget *pwAnalysis;
extern GtkWidget *pwBoard;
extern GtkWidget *pwCommentary;
extern GtkWidget *pwGrab;
extern GtkWidget *pwMain;
extern GtkWidget *pwMessageText;
extern GtkWidget *pwMoveAnalysis;
extern GtkWidget *pwOldGrab;
extern GtkWidget *pwPanelVbox;
extern GtkWidget *pwPanelPane;
extern void GTKSetPanelPaneOpen(int f);
extern GdkPixbuf *PlayerRoundPicture(const char *szName, int kind, int size);       /* round picture of a player (list) */
extern GdkPixbuf *PlayerSquarePicture(const char *szName, int kind, int size);      /* big square picture (player card) */
extern gchar *PlayerPhotoPath(const char *szName);      /* photo file a human player chose (g_free the result) */
extern void GTKMatchStarting(void);    /* a new match is starting (forgets an old rematch unless it is the rematch) */
extern void GTKMatchOver(void);         /* the match is over: show Rematch if it can be played again */
extern void GTKRematch(void);           /* the same match again */
extern int GTKInReviewMode(void);       /* TRUE in the analysis layout */
extern void GTKMatchSaved(void);       /* the finished match was saved: leaving it asks nothing */
extern void GTKSetReviewMode(int f);   /* analysis layout: no left menu, no Undo/Hint/Resign/Save */
extern int fGUILeftMenu;        /* the left panel is open (set gui leftmenu) */
extern GtkWidget *GTKAnalysisLevelCombo(void);  /* the predefined analysis levels, for the new Settings dialog */
extern int GTKAnalysisLevelLoad(GtkWidget * combo);
extern const char *GTKAnalysisLevelText(int iCombo);
extern void GTKAnalysisLevelApply(GtkWidget * combo);
extern void GTKAnalysisAdvanced(GtkWidget * parent);    /* detail table of the analysis level only */
extern void GTKHintAdvanced(GtkWidget * parent);        /* detail table of the hint/tutor level only */
extern void GTKLanguageDialog(void);
extern void GTKPlayersDialog(void);
extern int GTKPanelActive(const char *szAction);
extern void GTKPanelToggle(const char *szAction);
extern void GTKShortcutsDialog(void);    /* the flag dialog for choosing the program language */
extern char szGUIFavouriteBoards[512];     /* titles of the four favourite board designs, "|" between (set gui favouriteboards) */
extern int fGUIUndoStep;      /* Undo takes back one checker move at a time (set gui undostep) */
extern void GTKUndoUser(void);
extern void GTKEditAnalyze(void);       /* "Analyze this position" of the position editor */
extern int fGUIDeveloper;    /* developer mode: the Developer card in Settings > Advanced (set gui developer) */
extern int fGUIClassicMenu;    /* the classic GNU menu bar is shown, developers only (set gui classicmenu) */
extern void GTKLeftMenuSync(void);      /* show or hide the left panel as the setting says */
extern void GTKQuickSettingsSync(void); /* the switches of the left menu follow the settings */
extern void GTKNavigate(int which);     /* 0 = Home (start screen), 1 = Statistics, 2 = Settings */
extern int nPlayLevel;           /* Play screen: ply level of the vs Computer card (0-4) */
extern int fAnalyzeAfterMatch;  /* Play screen: analyse the match automatically when it is over */
extern void GTKScheduleAnalyzeAfterMatch(void);
extern void GTKShowGamePage(void);
extern void GTKShowStartPage(void);
extern void GTKScheduleStartPage(void);
extern GtkWidget *pwToolbar;
extern GtkWidget *pwGnubgID;
extern guint nNextTurn;         /* GTK idle function */
extern int fEndDelay;
extern int fNeedPrompt;
extern int frozen;
extern int fTTY;
extern int fX;
extern int fToolbarShowing;
extern int inCallback;
extern unsigned int nDelay;
extern GtkWidget *hpaned;
extern GtkWidget *pom;
extern moverecord *pmrCurAnn;

extern char *ReturnHits(TanBoard anBoard);
extern gboolean ShowGameWindow(void);
#if !GTK_CHECK_VERSION(4,0,0)
extern gint MoveListClearSelection(GtkWidget * pw, GdkEventSelection * pes, hintdata * phd);
#endif
extern gint NextTurnNotify(gpointer p);
extern GList *MoveListGetSelectionList(const hintdata * phd);
extern GtkWidget *GetPanelWidget(gnubgwindow window);
extern GtkWidget *GL_Create(void);
extern int ArePanelsDocked(void);
extern int ArePanelsShowing(void);
extern int DockedPanelsShowing(void);
extern int edit_new(unsigned int length);
#if ! GTK_CHECK_VERSION(3,0,0)
extern int GetPanelWidth(gnubgwindow panel);
#endif
extern int GTKGetManualDice(unsigned int an[2]);
extern int GTKGetMove(int anMove[8]);
extern int GtkTutor(char *sz);
extern int IsPanelDocked(gnubgwindow window);
extern int IsPanelShowVar(gnubgwindow panel, void *p);
extern int SetMainWindowSize(void);
extern move *MoveListGetMove(const hintdata * phd, GList * pl);
extern void CommentaryChanged(GtkWidget * pw, GtkTextBuffer * buffer);
extern void DisplayWindows(void);
extern void DockPanels(void);
extern void FullScreenMode(int state);
extern void GetFullscreenWindowSettings(int *panels, int *ids, int *maxed);
#if !GTK_CHECK_VERSION(4,0,0)
extern void GetStyleFromRCFile(GtkStyle ** ppStyle, const char *name, GtkStyle * psBase);
#endif
extern void GL_SetNames(void);
extern void GTKAddGame(moverecord * pmr);
extern void GTKAddMoveRecord(moverecord * pmr);
extern void GTKAllowStdin(void);
extern void GTKBearoffProgress(int i);
extern void GTKCalibrationEnd(void *context);
extern void *GTKCalibrationStart(void);
extern void GTKCalibrationUpdate(void *context, float rEvalsPerSec);
extern void GtkChangeLanguage(void);
extern void GTKClearMoveRecord(void);
extern void GTKCommandShowCredits(GtkWidget * pw, GtkWidget * parent);
extern void GTKCubeHint(moverecord * pmr, const matchstate * pms, int did_double, int did_take, int hist);
extern void GTKDelay(void);
extern void GTKDisallowStdin(void);
extern void GTKDumpStatcontext(int game);
extern void GTKEval(char *szOutput);
extern void GTKFreeze(void);
extern void GL_Redraw(void);
extern void GL_ShowMarks(int f);
extern void GL_ScrollToCurrent(void);
extern void GTKRunMainAction(const char *szAction);
extern void GTKUpdateMainTitle(const char *szFile);
extern int GL_ChequerMark(void *pmr);
extern void GTKHelp(char *sz);
extern void GTKOpenSharkHelp(const char *page);
extern void GTKHint(moverecord * pmr, int hist);
extern void GTKMatchInfo(void);
extern void GTKNew(void);
extern void GTKOutput(const char *sz);
extern void GTKOutputErr(const char *sz);
extern void GTKOutputNew(void);
extern void GTKClearStatus(void);       /* empty the status bar (new match; messages also expire by themselves) */
extern void GTKOutputX(void);
extern void GTKPopGame(int i);
extern void GTKPopMoveRecord(moverecord * pmr);
extern void GTKProgressEnd(void);
extern void GTKProgressStart(const char *sz);
extern void GTKProgressStartValue(char *sz, int iMax);
extern void GTKProgressValue(int iValue, int iMax);
extern void GTKProgress(void);
extern void GTKRecordShow(FILE * pfIn, char *sz, char *szPlayer);
extern void GTKRegenerateGames(void);
extern void GTKResign(gpointer p, guint n, GtkWidget * pw);
extern void GTKResignHint(float arOutput[], float rEqBefore, float rEqAfter, cubeinfo * pci, int fMWC);
extern void GTKResumeInput(void);
extern void GTKSaveSettings(void);
extern void GTKSetCube(gpointer p, guint n, GtkWidget * pw);
extern void GTKSetDice(gpointer p, guint n, GtkWidget * pw);
extern void GTKSetGame(int i);
extern void GTKSetMoveRecord(moverecord * pmr);
extern void GTKSet(void *p);
extern void GTKShowBuildInfo(GtkWidget * pw, GtkWidget * pwParent);
extern void GTKShowCalibration(void);
extern void GTKShowScoreSheet(void);
extern void GTKShowVersion(void);
extern void GTKSuspendInput(void);
extern void GTKLeftMenuLock(int f);     /* no-human match running: the left menu is closed and cannot be opened */
extern void GTKTextToClipboard(const char *text);
extern void GTKTextWindow(const char *szOutput, const char *title, dialogtype type, GtkWidget * parent);
extern void GTKThaw(void);
extern void HideAllPanels(gpointer p, guint n, GtkWidget * pw);
extern void HintDoubleClick(GtkTreeView * treeview, GtkTreePath * path, GtkTreeViewColumn * col, hintdata * phd);
extern void HintSelect(GtkTreeSelection * selection, hintdata * phd);
extern void HintUpdateArrows(hintdata * phd);
extern void InitGTK(int *argc, char ***argv);
extern void MoveListCreate(hintdata * phd);
extern void MoveListFreeSelectionList(GList * pl);
extern void MoveListShowToggledClicked(GtkWidget * pw, hintdata * phd);
extern void MoveListUpdate(const hintdata * phd);
extern void OK(GtkWidget * pw, int *pf);
extern void PanelHide(gnubgwindow panel);
extern void PanelShow(gnubgwindow panel);
extern void RefreshGeometries(void);
extern void RunGTK(GtkWidget * pwSplash, char *commands, char *python_script, char *match);
extern void SetAnnotation(moverecord * pmr);
extern void SetAnalysis(gpointer p, guint n, GtkWidget * pw);
extern void SetMET(GtkWidget * pw, gpointer p);
extern void SetPanelWidget(gnubgwindow window, GtkWidget * pWin);
extern void SetRollouts(gpointer p, guint n, GtkWidget * pwIgnore);
extern void SetToolbarStyle(int value);
extern void setWindowGeometry(gnubgwindow window);
extern void ShowAllPanels(gpointer p, guint n, GtkWidget * pw);
extern void ShowHidePanel(gnubgwindow panel);
extern void ShowList(char *psz[], const char *szTitle, GtkWidget * parent);
extern void ShowMove(hintdata * phd, int f);
extern void SwapBoardToPanel(int ToPanel, int updateEvents);
extern void DoHideAllPanels(int updateEvents);

#if GTK_CHECK_VERSION(3,0,0)
extern void ToggleEdit(GtkWidget *widget, gpointer user_data);
#else
extern void ToggleEdit(GtkToggleAction * action, gpointer user_data);
#endif

#if GTK_CHECK_VERSION(4,0,0)
extern void ToggleClockwise(GtkWidget *widget, gpointer user_data);
extern void ToggleDockPanels(GtkWidget *widget, gpointer user_data);
#else
extern void ToggleClockwise(GtkToggleAction * action, gpointer user_data);
extern void ToggleDockPanels(GtkToggleAction * action, gpointer user_data);
#endif

extern void GTKUndo(void);
extern void ShowToolbar(void);
extern void HideToolbar(void);
extern void MoveListDestroy(void);

#if defined(HAVE_LIB_READLINE)
extern int fReadingCommand;
extern void ProcessInput(char *sz);
#endif

#if defined(USE_BOARD3D)
extern void SetSwitchModeMenuText(void);
#endif

extern void AddText(GtkWidget* pwBox, char* Text);
extern void drawArrow (cairo_t *cr, double start_x, double start_y, double end_x, double end_y);
extern void
BuildRadioButtons(GtkWidget* pwvbox, GtkWidget* apwScoreMapFrame[], const char* frameTitle, const char* frameToolTip, const char* labelStrings[],
    int labelStringsLen, int toggleDefault);


extern gchar* underscore_escape(const gchar*);
#endif
