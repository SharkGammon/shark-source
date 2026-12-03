/*
 * Copyright (C) 2002-2004 Joern Thyssen <jthyssen@dk.ibm.com>
 * Copyright (C) 2003-2017 the AUTHORS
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
 * $Id: openurl.c,v 1.31 2017/09/10 11:57:41 plm Exp $
 */

#include "config.h"
#include <stdio.h>
#include <stdlib.h>
#include "backgammon.h"
#include "openurl.h"
#if defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#else
#include <string.h>
#endif                          /* _WIN32 */
static gchar *web_browser = NULL;

extern const gchar *
get_web_browser(void)
{
    const gchar *pch;
#if defined(_WIN32)
    if (!web_browser || !*web_browser)
        return ("");
    else
#else
    if (web_browser && *web_browser)
#endif
        return web_browser;
    if ((pch = g_getenv("BROWSER")) == NULL) {
#if defined(__APPLE__)
        pch = "open";
#else
        pch = OPEN_URL_PROG;
#endif
    }
    return pch;
}


extern char *
set_web_browser(const char *sz)
{
    g_free(web_browser);
    web_browser = g_strdup(sz ? sz : "");
    return web_browser;
}

/* Windows: ShellExecute drops the "#anchor" of a file:// address, so a page cannot be opened at a section.
 * This starts the user's default web browser directly (its "open" command from the registry) with the full
 * address. Returns FALSE if that is not possible; the caller then uses OpenURL (the anchor is lost). */
extern int
OpenURLWithAnchor(const char *szURI)
{
#if defined(_WIN32)
    static const char *const aszProto[2] = { "https", "http" };
    int i;

    for (i = 0; i < 2; i++) {
        char key[512], prog[256], cmd[2048];
        DWORD cb = sizeof(prog);
        gchar *c, *p, *full;
        gchar **argv = NULL;
        GError *error = NULL;
        gboolean ok;

        g_snprintf(key, sizeof(key), "Software\\Microsoft\\Windows\\Shell\\Associations\\UrlAssociations\\%s\\UserChoice",
                   aszProto[i]);
        if (RegGetValueA(HKEY_CURRENT_USER, key, "ProgId", RRF_RT_REG_SZ, NULL, prog, &cb) != ERROR_SUCCESS)
            continue;
        g_snprintf(key, sizeof(key), "%s\\shell\\open\\command", prog);
        cb = sizeof(cmd);
        if (RegGetValueA(HKEY_CLASSES_ROOT, key, NULL, RRF_RT_REG_SZ, NULL, cmd, &cb) != ERROR_SUCCESS)
            continue;

        c = g_strdup(cmd);
        if ((p = strstr(c, "%1")) == NULL && (p = strstr(c, "%L")) == NULL && (p = strstr(c, "%l")) == NULL) {
            g_free(c);
            continue;
        }
        *p = '\0';
        full = g_strconcat(c, szURI, p + 2, NULL);
        g_free(c);
        ok = g_shell_parse_argv(full, NULL, &argv, NULL);
        g_free(full);
        if (!ok)
            continue;
        ok = g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, &error);
        g_strfreev(argv);
        if (error)
            g_error_free(error);
        if (ok)
            return TRUE;
    }
    return FALSE;
#else
    (void) szURI;
    return FALSE;
#endif
}

extern void
OpenURL(const char *szURL)
{
    const gchar *browser = get_web_browser();
    gchar *commandString;
    GError *error = NULL;
    if (!(browser) || !(*browser)) {
#if defined(_WIN32)
        ptrdiff_t win_error;
        gchar *url = g_filename_to_uri(szURL, NULL, NULL);
        win_error = (ptrdiff_t) ShellExecute(NULL, TEXT("open"), url ? url : szURL, NULL, ".\\", SW_SHOWNORMAL);
        if (win_error >= 0 && win_error < 33)
            outputerrf(_("Failed to perform default action on " "%s. Error code was %d"), url, (int)win_error);
        g_free(url);
        return;
#endif
    }
    commandString = g_strdup_printf("'%s' '%s'", browser, szURL);
    if (!g_spawn_command_line_async(commandString, &error)) {
        outputerrf(_("Browser couldn't open file (%s): %s\n"), commandString, error->message);
        g_error_free(error);
    }
    return;
}
