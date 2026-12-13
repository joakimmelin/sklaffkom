/* admin.c */

/*
 *   SklaffKOM, a simple conference system for UNIX.
 *
 *   Copyright (C) 1993-1994  Torbj|rn B}}th, Peter Forsberg, Peter Lindberg,
 *                            Odd Petersson, Carl Sundbom
 *
 *   Program dedicated to the memory of Staffan Bergstr|m.
 *
 *   For questions about this program, mail sklaffkom@sklaffkom.se
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2, or (at your option)
 *   any later version.
 *
 *   This program is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with this program; if not, write to the Free Software
 *   Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
 */

#include <sys/stat.h>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <sys/wait.h>
#include <pwd.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>

#include "sklaff.h"
#include "ext_globals.h"


/*
 * sklaff_storage_ok_for_prompt - cheap airbag before unread scans.
 *
 * The prompt code calls more_comment(), more_text() and more_conf().  Those
 * functions walk the SklaffKOM database.  If an external tosser/importer has
 * created root-owned or otherwise unreadable files under SKLAFF_DB/CONF_FILE,
 * old SklaffKOM code may continue after failed open/read and crash.
 *
 * This guard does not fix the bad files.  It detects the common damage once
 * per login, writes a useful debug message and lets the user reach a prompt
 * instead of segfaulting.
 *
 * modified on 2026-07-09, PL
 */

static int Prompt_storage_checked = 0;
static int Prompt_storage_ok = 1;
static int Prompt_storage_warned = 0;
static LONG_LINE Prompt_storage_path;
static LINE Prompt_storage_error;

/*
 * Rookie tips are shown once, immediately before the first command prompt.
 * Keeping this separate from Alternate_intro makes Rookie mode work with
 * both the original and alternative login screens.
 */
static int Rookie_tip_pending = 0;

static void display_rookie_tip(void);

static int
set_prompt_storage_error(const char *path, const char *op)
{
    int e = errno;

    if (path == NULL)
        path = "(null)";
    if (op == NULL)
        op = "open";

    snprintf(Prompt_storage_path, sizeof(Prompt_storage_path), "%s", path);
    snprintf(Prompt_storage_error, sizeof(Prompt_storage_error),
        "%s: %s", op, strerror(e));

    return -1;
}

static int
check_prompt_open_file(const char *path, int flags, const char *op)
{
    int fd;

    fd = open(path, flags);
    if (fd == -1)
        return set_prompt_storage_error(path, op);

    close(fd);
    return 0;
}

static int
check_prompt_readable_file(const char *path)
{
    return check_prompt_open_file(path, O_RDONLY, "open");
}

static int
check_prompt_writable_file(const char *path)
{
    return check_prompt_open_file(path, O_RDWR, "open rw");
}

static int
check_prompt_optional_writable_file(const char *path)
{
    int fd;

    fd = open(path, O_RDWR);
    if (fd == -1) {
        if (errno == ENOENT)
            return 0;
        return set_prompt_storage_error(path, "open rw");
    }

    close(fd);
    return 0;
}

static int
check_prompt_db_tree(const char *dir)
{
    DIR *dp;
    struct dirent *de;
    struct stat st;
    LONG_LINE path;

    dp = opendir(dir);
    if (dp == NULL)
        return set_prompt_storage_error(dir, "opendir");

    while ((de = readdir(dp)) != NULL) {
        if (!strcmp(de->d_name, ".") || !strcmp(de->d_name, ".."))
            continue;

        if (snprintf(path, sizeof(path), "%s/%s", dir, de->d_name) >=
            (int)sizeof(path)) {
            closedir(dp);
            errno = ENAMETOOLONG;
            return set_prompt_storage_error(dir, "path too long");
        }

        if (lstat(path, &st) == -1) {
            closedir(dp);
            return set_prompt_storage_error(path, "lstat");
        }

        if (S_ISDIR(st.st_mode)) {
            if (check_prompt_db_tree(path) == -1) {
                closedir(dp);
                return -1;
            }
        } else if (S_ISREG(st.st_mode)) {
            if (check_prompt_readable_file(path) == -1) {
                closedir(dp);
                return -1;
            }
        }
    }

    closedir(dp);
    return 0;
}

static int
sklaff_storage_ok_for_prompt(void)
{
    if (Prompt_storage_checked)
        return Prompt_storage_ok;

    Prompt_storage_checked = 1;
    Prompt_storage_ok = 0;
    Prompt_storage_path[0] = '\0';
    Prompt_storage_error[0] = '\0';

    /*
     * Many old SklaffKOM callers open CONF_FILE read/write even when they
     * mainly read it.  Check O_RDWR here so the guard matches real use.
     */
    if (check_prompt_writable_file(CONF_FILE) == -1)
        return 0;

    if (check_prompt_optional_writable_file(ACTIVE_FILE) == -1)
        return 0;

    if (check_prompt_db_tree(SKLAFF_DB) == -1)
        return 0;

    Prompt_storage_ok = 1;
    return 1;
}

static void
warn_prompt_storage_problem(void)
{
    if (Prompt_storage_warned)
        return;

    Prompt_storage_warned = 1;

    if (Prompt_storage_path[0] == '\0')
        snprintf(Prompt_storage_path, sizeof(Prompt_storage_path), "%s", CONF_FILE);
    if (Prompt_storage_error[0] == '\0')
        snprintf(Prompt_storage_error, sizeof(Prompt_storage_error),
            "open: %s", strerror(errno));

    /*
     * Keep these as separate log entries.  Building one long formatted
     * string can trigger -Wformat-truncation with -Werror on fortified
     * builds, even though the user-facing message below is fine.
     */
    debuglog("storage check before prompt failed", 1);
    debuglog(Prompt_storage_path, 1);
    debuglog(Prompt_storage_error, 1);

    output("\n\nInternt lagringsfel: SklaffKOM kan inte läsa databasen.\n");
    output("Kontakta SysOP. Teknisk detalj: %s (%s)\n\n",
        Prompt_storage_path, Prompt_storage_error);
}


/*
 * display_prompt - displays default prompt
 * args: prompt displayed (p), old prompt (oldp), type of prompt (type)
 * ret: pointer to prompt displayed
 */

char *
display_prompt(char *p, char *oldp, int type)
{
    int y;

    if (Change_prompt) {
        Nextconf = -1;
        Nexttext = -1;
        if (!sklaff_storage_ok_for_prompt()) {
            warn_prompt_storage_problem();
            Change_prompt = 0;
            if (End_default) {
                strcpy(p, MSG_ENDPROMPT);
            } else {
                strcpy(p, MSG_TIMEPROMPT);
            }
        } else if (more_comment())
            strcpy(p, MSG_REPLYPROMPT);
        else if (more_text())
            strcpy(p, MSG_TEXTPROMPT);
        else if (more_conf() != -1)
            strcpy(p, MSG_CONFPROMPT);
        else {
            Change_prompt = 0;
            if (End_default) {
                strcpy(p, MSG_ENDPROMPT);
            } else {
                strcpy(p, MSG_TIMEPROMPT);
            }
        }
    } else {
        if (End_default) {
            strcpy(p, MSG_ENDPROMPT);
        } else {
            strcpy(p, MSG_TIMEPROMPT);
        }
    }
    /*
     * Show the Rookie tip at the common point just before the first prompt.
     * By now Current_conf has been selected, regardless of intro style.
     */
    if (Rookie_tip_pending) {
        display_rookie_tip();
        Rookie_tip_pending = 0;
    }

    if (type == 0) {
        output("%s " PROMPT , p);
    } else if (strcmp(oldp, p)) {
        y = (int)strlen(oldp) + 1 + (int)(sizeof(PROMPT) - 1);
        clear_prompt_cols(y);
        output("\007%s " PROMPT , p);
    }
    Lines = 1;
    return p;
}

static void
display_rookie_idle_tip(void)
{
    unsigned int tip;

    /*
     * Good enough for friendly login-tip variation without relying
     * on the program-wide rand()/srand() state.
     */
    tip = ((unsigned int)time(NULL) ^ (unsigned int)Uid) % 4;

    switch (tip) {
    case 0:
        output_ansi_fmt(GREEN "%s\n\n" DOT,
            "%s\n\n", MSG_ROOKIE_TIP_CONFS);
        break;

    case 1:
        output_ansi_fmt(GREEN "%s\n\n" DOT,
            "%s\n\n", MSG_ROOKIE_TIP_GAMES);
        break;

    case 2:
        output_ansi_fmt(GREEN "%s\n\n" DOT,
            "%s\n\n", MSG_ROOKIE_TIP_WHO);
        break;

    default:
        output_ansi_fmt(GREEN "%s\n\n" DOT,
            "%s\n\n", MSG_ROOKIE_TIP_HELP);
        break;
    }
}

/*
 * display_rookie_tip - display a contextual Rookie-mode login tip.
 *
 * If there are unread texts in the current conference or elsewhere,
 * explain the ENTER workflow.  Otherwise display one of the idle tips.
 */
static void
display_rookie_tip(void)
{
    int left;
    int has_unread;

    if (!Rookie_mode)
        return;

    left = num_unread(Uid, Current_conf,
        last_text(Current_conf, Uid));

    has_unread = (left > 0 || more_conf() != -1);

    if (has_unread) {
        output_ansi_fmt(
            GREEN "%s\n\n" DOT,
            "%s\n\n",
            MSG_ALT_ROOKIE_TIP01
        );
    } else {
        display_rookie_idle_tip();
    }
}

/*
 * display_alternative_intro_finish - display current conference
 * and unread count
 */

void
display_alternative_intro_finish(void)
{
    LINE confname;
    int left;

    conf_name(Current_conf, confname);

    output_ansi_fmt("\n%s " BR_YELLOW "%s.\n" DOT,
        "\n%s %s.\n", MSG_WHERE2, confname);

    left = num_unread(Uid, Current_conf,
        last_text(Current_conf, Uid));

    if (left == 0) {
        output("%s\n", MSG_ALT_NOUNREAD);
    } else if (left == 1) {
        output("%s\n", MSG_ALT_ONEUNREAD);
    } else {
        output_ansi_fmt("%s " CYAN "%d" DOT " %s\n",
            "%s %d %s\n",
            MSG_ALT_YOU_HAVE,
            left,
            MSG_ALT_UNREADTEXTS);
    }
    output("\n");
/*
    output_ansi_fmt("\n" YELLOW "%s%s, %s.\n" DOT,
        "\n%s%s, %s.\n",
        MSG_CPY1,
        sklaff_version,
        MSG_LANG);

    output("\n%s\n", MSG_ALT_COPYRIGHT);
    output("%s\n", MSG_ALT_LICENSE);
    output("%s\n", MSG_ALT_DEDICATION);
*/



}
/*
 * display_original_intro_header - display the original version and
 * copyright block
 */

static void
display_original_intro_header(void)
{
    output_ansi_fmt(YELLOW "%s%s, %s.\n\n" DOT, "%s%s, %s.\n\n",
        MSG_CPY1, sklaff_version, MSG_LANG);
    output_ansi_fallback(BR_BLUE MSG_CPY2 DOT, MSG_CPY2);
    output_ansi_fallback(BR_BLUE MSG_CPY3 DOT, MSG_CPY3);
    output_ansi_fallback(BR_BLUE MSG_CPY4 DOT, MSG_CPY4);
    output_ansi_fallback(BR_BLUE MSG_CPY4a DOT, MSG_CPY4a);
/*  output_ansi_fallback(BLUE MSG_CPY5 DOT, MSG_CPY5); */
    output_ansi_fallback(BR_BLUE MSG_CPY6 DOT, MSG_CPY6);
    output_ansi_fallback(BR_BLUE MSG_CPY7 DOT, MSG_CPY7);
    output_ansi_fallback(BR_BLUE MSG_CPY8 DOT, MSG_CPY8);
    output_ansi_fallback(BR_BLUE MSG_CPY9 DOT, MSG_CPY9);
}


/*
 * display_original_intro_user - display the original news and
 * personal welcome block
 */

static void
display_original_intro_user(void)
{
    LINE name;
    struct USER_ENTRY *ue;

    dlog(6, "We try to display news-file");
    display_news();

    snprintf(name, sizeof(name), "display_welcome(): smta");
    debuglog(name, 6);
    send_msg_to_all(MSG_LOGIN, "");

    user_name(Uid, name);
    /* output("\n%s, %s.\n", MSG_WELCOME, name); */
    output_ansi_fmt("\n%s, " BR_YELLOW "%s.\n" DOT,
        "\n%s, %s.\n", MSG_WELCOME, name);

    ue = get_user_struct(Uid);
    if (ue->last_session) {
        time_string(ue->last_session, name, 0);
        down_string(name);
        output_ansi_fmt("\n%s" CYAN " %s\n" DOT,
            "\n%s %s\n", MSG_LASTHERE, name);
    }
}

/*
 * wait_for_intro_continue - pause before entering the main interface
 */

static void
wait_for_intro_continue(void)
{
    LINE answer;

    output("\n%s", MSG_INTRO_CONTINUE);
    input("", answer, LINE_LEN, 0, 0, 1);
}

/*
 * news_file_available - check whether there is a news file that
 * this language version of SklaffKOM can display.
 */
static int
news_file_available(void)
{
#ifdef SWEDISH
    if (file_exists(NEWS_FILE_SWE) != -1)
        return 1;
#else
    if (file_exists(NEWS_FILE_ENG) != -1)
        return 1;
#endif

    /*
     * The generic news file is the fallback.
     */
    if (file_exists(NEWS_FILE) != -1)
        return 1;

    return 0;
}

/*
 * display_alternative_intro_user - display rookie information, news,
 * and the personal welcome part of the alternative login screen
 */

static void
display_alternative_intro_user(void)
{
    LINE name;
    struct USER_ENTRY *ue;

    int intro_shown = 0;
    int news_shown = 0;

    /*
     * Rookie information is only shown while Rookie mode is enabled.
     */
    if (Rookie_mode) {
        display_intro();
        intro_shown = 1;
    }

    /*
     * TODO: Later, only display news when the file has changed since
     * the user last saw it.
     */
    if (news_file_available()) {
        dlog(6, "We try to display news-file");
        display_news();
        news_shown = 1;
    }

    /*
     * Only pause and clear the screen if we actually displayed
     * rookie information or news.
     */
    if (intro_shown || news_shown) {
        wait_for_intro_continue();
        clear_screen();
    }

    /*
    * Sklaff version goes here for now
    */
    output_ansi_fmt("\n" DOT "%s%s, %s.\n" DOT,
    "\n%s%s, %s.\n",
    MSG_CPY1,
    sklaff_version,
    MSG_LANG);

output("\n%s\n", MSG_ALT_COPYRIGHT);
output("%s\n", MSG_ALT_LICENSE);
/*output("%s\n", MSG_ALT_DEDICATION);*/



    snprintf(name, sizeof(name), "display_welcome(): smta");
    debuglog(name, 6);
    send_msg_to_all(MSG_LOGIN, "");

    user_name(Uid, name);
    output_ansi_fmt("\n%s, " BR_YELLOW "%s!\n" DOT,
        "\n%s, %s!\n", MSG_WELCOME, name);

    ue = get_user_struct(Uid);
    if (ue->last_session) {
        time_string(ue->last_session, name, 0);
        down_string(name);
        output_ansi_fmt("\n%s" CYAN " %s\n" DOT,
            "\n%s %s\n", MSG_LASTHERE, name);
    }
}

/*
 * display_welcome - displays welcome message and sets up new users
 */

void
display_welcome(void)
{
    LINE name, home, fname;
    int fd;
    struct SKLAFFRC *rc;

#ifdef MODEM_POOL
#ifdef MODEM_GROUP
#ifdef INET_GROUP
    char *hostname, *buf;

#endif
#endif
#endif
    Uid = getuid();
    user_dir(Uid, Home);
    mbox_dir(Uid, Mbox);
    Warning = 0;

    ActiveFD = -1;              /* Inactive active file descriptor */

    make_activity_note();       /* Touches the activity file */

    snprintf(name, sizeof(name), "login initialized");
    debuglog(name, 4);

    if (user_name(Uid, name) == NULL) {
        if (setup_new_user() == -1) {
            output("%s\n\n", MSG_CANTCREATE);
            sig_reset();
            tty_reset();
            exit(1);
        }
    }
    /* Debugging stuff */
/*    mempointer = 0;  */
/*    for(fd = 0; fd < 2000; fd++) memstack[fd] = 0L; */
    mlist = NULL;
    restart = 0;
    Change_prompt = 1;
    Change_msg = 1;
    Cont = 0;
    for (Comtop = 0; Comtop < HISTORY_SIZE; Comtop++)
        strcpy(Comstack[Comtop], "");
    Comtop = 0;
    strcpy(Overflow, "");
    strcpy(Sub, "");
    rc = read_sklaffrc(Uid);

    set_flags(rc->flags);

    /*
     * Rookie tips are now independent of Alternate_intro as it should be
     */
    Rookie_tip_pending = Rookie_mode;

	/*
     * If no character set has ever been selected, let SklaffKOM and
     * the terminal agree on one before displaying any localized text.
    */
#if ENABLE_CHARSET_HANDSHAKE
    if (!Utf8 && !Ibm && !Iso8859 && !Mac && !Force_sf7)
        (void) select_charset(1);
#endif
    if (Rookie_mode && !Alternate_intro) {
    display_intro();
    wait_for_intro_continue();
    clear_screen();
    }
    if (rc->timeout[0] != '\0') {
        Timeout = atoi(rc->timeout);
        if (Timeout) {
            alarm(60 * Timeout);
        }
    } else {
        Timeout = 0;
    }
    if (!Alternate_intro)
        display_original_intro_header();

#ifdef MODEM_POOL
#ifdef MODEM_GROUP
#ifdef INET_GROUP
    hostname = get_hostname();
    if (strstr(hostname, MODEM_POOL)) {
        if (getgid() == INET_GROUP) {
            strcpy(fname, INET_FILE);
        } else {
            strcpy(fname, PAY_FILE);
        }
        if ((strstr(rc->paid, "no") && (getgid() == MODEM_GROUP))
            || (getgid() == INET_GROUP)) {

            if ((fd = open_file(fname, OPEN_QUIET)) == -1) {
                return;
            }
            if ((buf = read_file(fd)) == NULL) {
                return;
            }
            if (close_file(fd) == -1) {
                return;
            }
            output("\n%s\n", buf);
            free(buf);
            sig_reset();
            tty_reset();
            exit(1);
        }
    }
#endif
#endif
#endif
    free(rc);
    if (add_active() == -1) {
        output("%s\n", MSG_CANTADD);
        sig_reset();
        tty_reset();
        exit(1);
    }
    strcpy(home, Home);
    strcat(home, MSG_FILE);
    if ((fd = create_file(home)) == -1) {
        output("%s\n", MSG_NOTELL);
        sig_reset();
        tty_reset();
        exit(1);
    }
    if (close_file(fd) == -1) {
        output("%s\n", MSG_CLOSETELL);
        sig_reset();
        tty_reset();
        exit(1);
    }
    if (Alternate_intro)
        display_alternative_intro_user();
    else
        display_original_intro_user();

    /*
     * Several setup paths after the welcome text may touch CONF_FILE before
     * display_prompt() gets a chance to run its storage guard.  If an external
     * importer has replaced CONF_FILE with a root-owned file, fail here with
     * a useful error instead of letting old code segfault later.
     */
    if (check_prompt_writable_file(CONF_FILE) == -1) {
        warn_prompt_storage_problem();
        sig_reset();
        tty_reset();
        exit(1);
    }

    cstack = NULL;
    ustack = NULL;
    ustack2 = NULL;
    rstack = NULL;
}

/*
 * display_news - display news file
 * Moved to lib/helpers.c and made multilingual as it always should have been :)
 * PL 2025-09-25
*/

/*
 * check_open - check if SklaffKOM login is allowed
 */

void
check_open(void)
{
    int fd;
    char *buf;

    Rot13 = 0;

    if ((fd = open_file(DOWN_FILE, OPEN_QUIET)) == -1) {
        return;
    }
    if ((buf = read_file(fd)) == NULL) {
        return;
    }
    if (close_file(fd) == -1) {
        return;
    }
    output("\n%s\n", buf);
    free(buf);
    sig_reset();
    tty_reset();
    exit(0);
}

/*
 * strip_string - strip string of all nonalphanumeric
 * characters except those in in rmstr
 * returns: no of charachters removed
 */

int
strip_string(char *str, char *rmstr)
{
    char *s1, *s2;
    int n;

    n = 0;
    s1 = str;
    s2 = str;

    while (*s1) {
        if (isalnum(*s1) || strchr(rmstr, *s1) != NULL) {
            *s2 = *s1;
            s2++;
        } else
            n++;
        s1++;
    }
    *s2 = 0;
    return n;
}


/*
 * out_onoff - display flag status
 * args: flag status (tmp)
 */

void
out_onoff(int tmp)
{
    if (tmp)
        output("%s  ", MSG_ON);
    else
        output("%s  ", MSG_OFF);
}

int
grep(int conf, char *search)
{
    LONG_LINE dirname, lineread, tsear, greparg;
    LINE cwd;
    int found = 0, failed = 0;
    long lasttext = last_text(conf, Uid), curtext;

    if (conf)
        snprintf(dirname, sizeof(dirname), "%s/%d", SKLAFF_DB, conf);
    else
        strlcpy(dirname, Mbox, sizeof(dirname));

    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        perror("getcwd");
        return -1;
    }
    if (chdir(dirname) != 0) {
        perror("chdir (to dirname)");
        return -1;
    }

    /* Preserve the historical search-string filtering. */
    strlcpy(tsear, search, sizeof(tsear));
    strip_string(tsear, " {}]|[:\\");

    /* Search 100 texts at a time, as before, allowing interruption. */
    for (curtext = 0; found < 2 && curtext <= lasttext; curtext += 100) {
        glob_t paths = {0};
        int gr, fd[2], status;
        pid_t child;
        FILE *stream;
        char *argv[112];
        char optionbuf[] = GREP_ARGS;
        char *option, *saveptr = NULL;
        size_t i, argc = 0;

        /* Expand exactly the same numbered filenames as the old shell. */
        if (curtext == 0) {
            gr = glob("[1-9]", 0, NULL, &paths);
            if (gr == 0 || gr == GLOB_NOMATCH)
                gr = glob("[1-9][0-9]", gr == 0 ? GLOB_APPEND : 0,
                          NULL, &paths);
        } else {
            snprintf(greparg, sizeof(greparg), "%ld[0-9][0-9]",
                     curtext / 100);
            gr = glob(greparg, 0, NULL, &paths);
        }
        if (gr != 0 && gr != GLOB_NOMATCH) {
            globfree(&paths);
            failed = 1;
            break;
        }
        if (paths.gl_pathc == 0) {
            globfree(&paths);
            continue;
        }

        argv[argc++] = (char *)GREP_BIN;
        for (option = strtok_r(optionbuf, " \t", &saveptr);
             option != NULL;
             option = strtok_r(NULL, " \t", &saveptr)) {
            if (argc + paths.gl_pathc + 4 >= sizeof(argv) / sizeof(argv[0])) {
                failed = 1;
                break;
            }
            argv[argc++] = option;
        }
        if (failed) {
            globfree(&paths);
            break;
        }
        argv[argc++] = "-e";
        argv[argc++] = tsear;
        argv[argc++] = "--";
        for (i = 0; i < paths.gl_pathc; i++)
            argv[argc++] = paths.gl_pathv[i];
        argv[argc] = NULL;

        if (pipe(fd) != 0) {
            globfree(&paths);
            failed = 1;
            break;
        }
        child = fork();
        if (child == 0) {
            uid_t euid = geteuid();
            close(fd[0]);
            if (dup2(fd[1], STDOUT_FILENO) == -1)
                _exit(127);
            close(fd[1]);
            /* Keep grep's diagnostics hidden, as in the old command. */
            {
                int devnull = open("/dev/null", O_WRONLY);
                if (devnull >= 0) {
                    (void)dup2(devnull, STDERR_FILENO);
                    close(devnull);
                }
            }
            /* Avoid losing SklaffKOM's setuid access across exec(). */
            if (setreuid(euid, euid) != 0)
                _exit(126);
            execv(GREP_BIN, argv);
            _exit(127);
        }
        close(fd[1]);
        if (child < 0) {
            close(fd[0]);
            globfree(&paths);
            failed = 1;
            break;
        }
        stream = fdopen(fd[0], "r");
        if (stream) {
            while (fgets(lineread, 80, stream) != NULL) {
                if (!found)
                    output("\n");
                found = 1;
                if (output("%s", lineread)) {
                    found = 2;
                    break;
                }
            }
            fclose(stream);
        } else {
            close(fd[0]);
            failed = 1;
        }
        while (waitpid(child, &status, 0) == -1 && errno == EINTR)
            ;
        globfree(&paths);
        if (failed)
            break;
    }

    if (chdir(cwd) != 0) {
        perror("chdir (restore cwd)");
        return -1;
    }
    tty_raw();
    sig_setup();
    if (failed) {
        output("%s\n\n", MSG_NOGREP);
        return -1;
    }
    return found;
}

/*
 * logout - exists SklaffKOM the right way
 * args: signal received or 0 (tmp)
 */

void
exec_logout(int tmp)
{
    LINE name, tmpdir;
    int fd, conf, i;
    long textnum, at;
    struct USER_ENTRY ue;
    char *buf, *oldbuf, *nbuf, *new_user, *tmpbuf;
    LONG_LINE tbuf;
    struct termios temp_mode;

#ifdef SIGXCPU
    if (tmp == SIGXCPU) {
        output("\n\n%s\n", MSG_CPUERR);
    }
#endif

#ifdef SIGXFSZ
    if (tmp == SIGXFSZ) {
        output("\n\n%s\n", MSG_DISKERR);
    }
#endif
    if (tmp == SIGPIPE) {
        output("\n\n%s\n", MSG_PIPEERR);
    }
    if (tmp == SIGTERM) {
        output("\n\n%s\n", MSG_OP);
    }
    if (tmp == SIGALRM) {
        output("\n\n%s\n", MSG_TIMEOUT);
    }
    if (tmp != 0) {
        snprintf(tmpdir, sizeof(tmpdir), "forced logout w/ sig %d begun", tmp);
        debuglog(tmpdir, 4);
    } else {
        snprintf(tmpdir, sizeof(tmpdir), "controlled logout begun");
        debuglog(tmpdir, 4);
    }

    sprintf(tmpdir, "/tmp/%d/%d.qwk", getpid(), getpid());
    if (file_exists(tmpdir) != -1) {
        unlink(tmpdir);
    }
    sprintf(tmpdir, "/tmp/%d", getpid());
    if (chdir(Home) != 0) {
    perror("chdir (Home)");  /* modified on 2025-07-25, PL due to compiler complaints */
    return;
    }
    rmdir(tmpdir);

    while (ustack) {
        textnum = pop_unread(&conf);
        mark_as_unread(textnum, conf);
    }

    sprintf(tmpdir, "  checking active time");
    debuglog(tmpdir, 6);

    if (tmp != SIGHUP) {
        at = active_time(Uid);

#if IBOL_LOGOUT_COUNT > 0
        if (tmp == 0 && !restart && Ibol_logout) {
            clear_screen();

            if (display_ibol_entries(IBOL_LOGOUT_COUNT) >= 0) {
                if (prompt_ibol_oneliner() == 1)
                    sleep(2);
            }
        }
#endif

        clear_screen();
        display_logout();
        output("\n");
        display_credits(); /* 2026-08-01 PL display credits during logout */

        if (at < 1L) {
            output("\n%s, %s.\n%s %s\n\n",
                MSG_WELBACK,
                user_name(Uid, name),
                MSG_ACTIVETIME,
                MSG_LESSMIN);
        } else if (at == 1L) {
            output("\n%s, %s.\n%s %s\n\n",
                MSG_WELBACK,
                user_name(Uid, name),
                MSG_ACTIVETIME,
                MSG_ONEMIN);
        } else {
            output("\n%s, %s.\n%s %ld %s\n\n",
            MSG_WELBACK,
            user_name(Uid, name),
            MSG_ACTIVETIME,
            at,
            MSG_MINUTES);
        }
        
        
        /*
        display_credits(); *//* 2026-08-01 PL display credits during logout */
        /*
        output("\n%s, %s.\n%s ",
            MSG_WELBACK, user_name(Uid, name), MSG_ACTIVETIME);

        if (at < 1L)
            output("%s\n\n", MSG_LESSMIN);
        else if (at == 1L)
            output("%s\n\n", MSG_ONEMIN);
        else
            output("%ld %s\n\n", at, MSG_MINUTES);
        */
        /* Modem-style logout sequence because why not PL 2025-09-25*/
        if (!restart) {
        /* But don't show unless we're truly logging out */
        sleep(1);
        output("ATH0\n");
        fflush(stdout);
        sleep(2);
        output("NO CARRIER\n\n");
        fflush(stdout);
        sleep(1);
        }
    }
    sprintf(tmpdir, "  removing from active list");
    debuglog(tmpdir, 6);
    if (ActiveFD != -1)
        close_file(ActiveFD);
    remove_active();

    sprintf(tmpdir, "  issuing logout msg");
    debuglog(tmpdir, 6);
    send_msg_to_all(MSG_LOGOUT, "");

    sprintf(tmpdir, "  updating user entry");
    debuglog(tmpdir, 6);
    if ((fd = open_file(USER_FILE, 0)) == -1) {
        sys_error("logout", 1, "open_file");
    }
    if ((buf = read_file(fd)) == NULL) {
        sys_error("logout", 2, "read_file");
    }
    oldbuf = buf;

    while (buf) {
        buf = get_user_entry(buf, &ue);
        if (ue.num == Uid)
            break;
    }

    if (ue.num == Uid) {
        ue.last_session = time(0);
        new_user = stringify_user_struct(&ue, tbuf);
        i = strlen(oldbuf) + LINE_LEN;
        nbuf = (char *) malloc(i);
        memset(nbuf, 0, i);

        tmpbuf = buf;

        tmpbuf--;
        while ((tmpbuf > oldbuf) && (*tmpbuf == '\n'))
            tmpbuf--;

        while ((tmpbuf > oldbuf) && (*tmpbuf != '\n'))
            tmpbuf--;

        if (tmpbuf > oldbuf)
            tmpbuf++;
        *tmpbuf = '\0';
        strcpy(nbuf, oldbuf);
        strcat(nbuf, new_user);
        strcat(nbuf, buf);
        critical();
        if (write_file(fd, nbuf) == -1) {
            sys_error("logout", 3, "write_file");
        }
    }
    free(oldbuf);

    if (close_file(fd) == -1) {
        sys_error("logout", 4, "close_file");
    }
    non_critical();

    sprintf(tmpdir, "  removing msg-file");
    debuglog(tmpdir, 6);
    strcpy(name, Home);
    strcat(name, MSG_FILE);
    unlink(name);

    sprintf(tmpdir, "  resetting tty");
    debuglog(tmpdir, 6);
    sig_reset();
    tty_reset();

    sprintf(tmpdir, "logout sequence completed, bye bye!");
    debuglog(tmpdir, 6);

    if (restart) {
        tcgetattr(0, &temp_mode);
        temp_mode.c_lflag &= ~HUPCL;
        tcsetattr(0, TCSANOW, &temp_mode);
    } else
        exit(0);
}

/*
 * exec_login - execute user login script
 */

void
exec_login(void)
{
    struct SKLAFFRC *rc;
    LINE cmdline, args;
    char *buf, *run;
    int (*fcn) (LINE);

    Logging_in = 1;

    rc = read_sklaffrc(Uid);
    if (rc != NULL) {
        if (strlen(rc->login)) {
            buf = rc->login;
            while (*buf) {
                run = cmdline;
                while ((*buf != '\n') && *buf) {
                    *run = *buf;
                    buf++;
                    run++;
                }
                *run = '\0';
                if (*buf)
                    buf++;
                if (strlen(cmdline) && ((fcn = parse(cmdline, args))
                        != (int (*) ()) 0)) {
                    if ((*fcn) (args) == -1) {
                        break;
                    }
                }
            }
        }
        free(rc);
    }
    Logging_in = 0;
}

/*
 * timeout - called by SIGALRM
 */

void
timeout(int sig)
{
    LINE name;

    if (Warning)
        exec_logout(SIGALRM);
    else {
        Warning = 1;
        sprintf(name, "timeout(): sm");
        debuglog(name, 6);
        send_msg(Uid, MSG_SAY, MSG_WARNING, 0);
        signal(SIGALRM, timeout);
        alarm(60);
    }
}

/*
 *  debuglog()
 */

void
debuglog(char *s, int level)
{
    if (level > LOGLEVEL)
        return;

    time_t now = time(NULL);
    struct tm tm;
    char tstr[32];
    char logname[256];
    char entry[700];

    
    localtime_r(&now, &tm); /* Safer localtime + formatted timestamp PL 2025-09-27 */
    strftime(tstr, sizeof(tstr), "%Y-%m-%d %H:%M:%S", &tm);

    
    char msg[512]; /* Sanitize message to one line PL 2025-09-27 */
    size_t n = 0;
    for (const char *p = s; *p && n + 1 < sizeof(msg); ++p)
        msg[n++] = (*p == '\n' || *p == '\r') ? ' ' : *p;
    msg[n] = '\0';


    snprintf(logname, sizeof(logname), "%s/%d.%d.log", LOGDIR, Uid, getpid()); /* snprintf instead of sprintf for safety */
    snprintf(entry, sizeof(entry), "%s : %d : %d : %s", tstr, Uid, getpid(), msg);

    FILE *fp = fopen(logname, "a");
    if (!fp) return;  /* Make sure we don't crash if logging doesn't work for any reason */

    fputs(entry, fp);
    fputc('\n', fp);
    fclose(fp);
}


/*
 * show_status - show status for an object
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
show_status(int num, int flag, int st_type)
{
    int u_num = -1, c_num = -1, first = 0, fd;
    char *u_name, *buf, *oldbuf, *c_name;
    static LINE home, cname, uname;
    static char tmp[512];
    struct SKLAFFRC *rc;
    struct CONF_ENTRY *ce;
    struct CONF_FTN_CONFIG ftnconf;
    struct CONFS_ENTRY cse;
    struct ACTIVE_ENTRY ae;
    struct passwd *pw;
    int ftn_found;
    time_t lastsess;

    if (num >= 0 && flag == USER) {
        u_num = num;
        u_name = uname;
        user_name(u_num, u_name);
        rc = read_sklaffrc(u_num);
        if (rc != NULL) {
            pw = getpwuid(u_num);
            if (st_type == STATUS_INTERNAL)
                output("\n%s    %s (%s)\n", MSG_NAMECOL, u_name, pw->pw_name);
            if (st_type == STATUS_EXTERNAL)
                outputex("\n%s    %s (%s)\n", MSG_NAMECOL, u_name, pw->pw_name);
			if (STATUS_INTERNAL == st_type) {
              	if (strlen(rc->user.adress) || strlen(rc->user.postnr) ||
    strlen(rc->user.ort)) {
    output(MSG_CITYCOL);
    first = 0;

    if (strlen(rc->user.adress)) {
        first = 1;
        output("%s\n", rc->user.adress);
    }

    if (strlen(rc->user.postnr) || strlen(rc->user.ort)) {
        if (first)
            output("         ");
        output("%s%s%s\n",
            rc->user.postnr,
            (strlen(rc->user.postnr) && strlen(rc->user.ort)) ? "  " : "",
            up_string(rc->user.ort));
    }
}
                if (strlen(rc->user.tele1) || strlen(rc->user.tele2) ||
                    strlen(rc->user.tele3)) {
                    output(MSG_TELECOL);
                    if (strlen(rc->user.tele1)) {
                        first = 1;
                        output("%s\n", rc->user.tele1);
                    }
                    if (strlen(rc->user.tele2)) {
                        if (first)
                            output("         ");
                        first = 1;
                        output("%s\n", rc->user.tele2);
                    }
                    if (strlen(rc->user.tele3)) {
                        if (first)
                            output("         ");
                        first = 1;
                        output("%s\n", rc->user.tele3);
                    }
                }
                if (strlen(rc->user.email1) || strlen(rc->user.email2)) {
                    output(MSG_EMAILCOL);
                    if (strlen(rc->user.email1)) {
                        first = 1;
                        output("%s\n", rc->user.email1);
                    }
                    if (strlen(rc->user.email2)) {
                        if (first)
                            output("         ");
                        first = 1;
                        output("%s\n", rc->user.email2);
                    }
                }
                if (strlen(rc->user.url)) {
                    output("%s%s\n", MSG_URLCOL, rc->user.url);
                }
                if (strlen(rc->user.org)) {
                    output("%s     %s\n", MSG_ORGCOL, rc->user.org);
                }
                if (strlen(rc->timeout)) {
                    first = atoi(rc->timeout);
                    if (first)
                        output("\n%s%s\n", MSG_INACT, rc->timeout);
                }
                pw = getpwuid(u_num);
                if (pw->pw_gid == MODEM_GROUP) {
                    first = atoi(rc->paydate);
                    if (first)
                        output("%s%s\n", MSG_PDATE, rc->paydate);
                    else
                        output("%s%s\n", MSG_PDATE, MSG_NOPAY);
                }
            }
            if (user_is_active(u_num)) {
                if ((ActiveFD = open_file(ACTIVE_FILE, 0)) == -1) {
                    sys_error("cmd_show_status", 1, "open_file");
                    return -1;
                }
                if ((buf = read_file(ActiveFD)) == NULL) {
                    sys_error("cmd_show_status", 2, "read_file");
                    return -1;
                }
                if (close_file(ActiveFD) == -1) {
                    sys_error("cmd_show_status", 3, "close_file");
                    return -1;
                }
                ActiveFD = -1;
                oldbuf = buf;
                buf = get_active_entry(buf, &ae);
                while (buf) {
                    if (ae.user == u_num) {
                        time_string(ae.login_time, tmp, 0);
                        if (st_type == STATUS_INTERNAL)
                            output("\n%s %s %s %s.\n\n", MSG_USERON,
                                tmp, MSG_FROM2, ltrim(ae.from));
                        if (st_type == STATUS_EXTERNAL)
                            outputex("\n%s %s %s %s.\n\n", MSG_USERON,
                                tmp, MSG_FROM2, ltrim(ae.from));
                        break;
                    }
                    buf = get_active_entry(buf, &ae);
                }
                free(oldbuf);
            } else {
                lastsess = last_session(u_num);
                if (lastsess) {
                    time_string(lastsess, tmp, 0);
                    if (st_type == STATUS_INTERNAL)
                        output("\n%s %s.\n\n", MSG_LASTON, tmp);
                    if (st_type == STATUS_EXTERNAL)
                        outputex("\n%s %s.\n\n", MSG_LASTON, tmp);
                }
            }
            if (strlen(rc->note) && st_type == STATUS_INTERNAL) {
                output("%s\n", MSG_NOTE);
                output("%s\n", rc->note);
            }
            if (strlen(rc->sig)) {
                if (st_type == STATUS_INTERNAL) {
                    output("%s\n", MSG_SIG);
                    output("%s\n", rc->sig);
                }
                if (st_type == STATUS_EXTERNAL) {
                    outputex("%s\n", MSG_SIG);
                    outputex("%s\n", rc->sig);
                }
            }
            free(rc);
            
			if (st_type == STATUS_INTERNAL) {
    struct LikeEntry *likes = get_user_likes(u_num);
    if (likes) {
        output("\nHyllade texter:\n");
        for (struct LikeEntry *l = likes; l; l = l->next) {
            output("  Möte %d, Text %ld (%s)\n",
                   l->confnum, l->textnum,
                   time_string_static(l->timestamp));  /* We will format this nicer soonish */
        }
        output("\n");
		free_like_list(likes);
    }
}
if (st_type == STATUS_EXTERNAL)
                return 0;

/* if (u_num != Uid) return 0;*/
            output("%s\n", MSG_SUBTO);
            user_dir(u_num, home);
            snprintf(tmp, sizeof(tmp), "%s%s", home, CONFS_FILE);
            if ((fd = open_file(tmp, 0)) == -1) {
                sys_error("cmd_show_status", 1, "open_file");
                return -1;
            }
            if ((buf = read_file(fd)) == NULL) {
                sys_error("cmd_show_status", 2, "read_file");
                return -1;
            }
            oldbuf = buf;
            if (close_file(fd) == -1) {
                sys_error("cmd_show_status", 3, "close_file");
                return -1;
            }
            while ((buf = get_confs_entry(buf, &cse)) != NULL) {
                free_confs_entry(&cse);
                sprintf(tmp, "%s/%d%s", SKLAFF_DB, cse.num, CONFRC_FILE);
                if (cse.num) {  /* We don't need to check mailbox */
                    /* if ((fd = open_file(tmp, 0)) == -1) {
                     * sys_error("cmd_show_status", 4, "open_file"); return
                     * -1; } */
                    ce = get_conf_struct(cse.num);

                    if (can_see_conf(Uid, cse.num, ce->type, ce->creator)) {
                        if (output("  %s\n", ce->name) == -1) {
                            /* if (close_file(fd) == -1) {
                             * sys_error("cmd_show_status", 5, "close_file");
                                return -1; } */ break;
                        }
                    }
                    /* if (close_file(fd) == -1) {
                     * sys_error("cmd_show_status", 6, "close_file"); return
                     * -1; } */
                } else {
                    conf_name(cse.num, tmp);
                    output("  %s\n", tmp);
                }
            }
            free(oldbuf);
            output("\n");
        }
    }
    if (num > 0 && flag == CONF) {
        c_num = num;
        c_name = cname;
        conf_name(c_num, c_name);
        ce = get_conf_struct(c_num);
        if (ce != NULL) {
            output("\n%s          %s\n", MSG_NAMECOL, c_name);
            char *desc = get_conf_description(c_num);
			if (desc && *desc) {
    		output("Beskrivning:   %s", desc);
			}
			free(desc);
			output(MSG_CONFTYPE);
            if (conf_is_news(ce->type)) {
                output("%s", MSG_NEWS2);
                if (conf_access_type(ce->type) == CLOSED_CONF)
                    output(" / %s", MSG_CLOSED2);
                else if (conf_access_type(ce->type) == SECRET_CONF)
                    output(" / %s", MSG_SECRET2);
                output("\n");
            } else if (conf_is_ftn(ce->type)) {
                output("%s", MSG_FTN);
                if (conf_access_type(ce->type) == CLOSED_CONF)
                    output(" / %s", MSG_CLOSED2);
                else if (conf_access_type(ce->type) == SECRET_CONF)
                    output(" / %s", MSG_SECRET2);
                output("\n");
            } else {
                switch (conf_access_type(ce->type)) {
                case OPEN_CONF:
                    output("%s\n", MSG_CONFDEFAULT);
                    break;
                case CLOSED_CONF:
                    output("%s\n", MSG_CLOSED2);
                    break;
                case SECRET_CONF:
                    output("%s\n", MSG_SECRET2);
                    break;
                default:
                    output("%s\n", MSG_UNKNOWNU);
                    break;
                }
            }
            /*
             * Show FTN routing information when this is an FTN conference
             * with a valid ftnconf file.
             */
            if (conf_is_ftn(ce->type)) {
                ftn_found = 0;

                if (conf_load_ftnconf(c_num, &ftnconf, &ftn_found) == 0 &&
                    ftn_found) {
                    output("%s%s\n", MSG_FTNDOMAINCOL, ftnconf.domain);
                    output("%s%s\n", MSG_FTNECHOAREA, ftnconf.tag);
                 }
            }
            
            if (ce->comconf)
                output("%s%s\n", MSG_CONFCOM,
                    conf_name(ce->comconf, tmp));
            time_string(ce->time, tmp, 0);
            output("%s%s %s ", MSG_CONFCREATE, tmp, MSG_BY);
            user_name(ce->creator, tmp);
            output("%s\n", tmp);
            output("%s %d\n", MSG_NUMTEXT, last_text(c_num, Uid));
            output("\n");
			//char *desc = get_conf_description(c_num);
			//if (desc && *desc) {
    		//	output("MSG_DESCRIBE "%s\n", desc);
			//	}
			//	free(desc);
			show_conf_likes(num);   /* 2025-10-25 PL */
        }
    } else if (c_num == 0) {
        output("\n%s\n\n", MSG_NOMBOXSTAT);
    }
    return 0;
}


static int
active_entry_cmp(const void *a, const void *b)
{
    const struct ACTIVE_ENTRY *ae1 = a;
    const struct ACTIVE_ENTRY *ae2 = b;

    int r = idle_time(ae1->user) - idle_time(ae2->user);

    if (r == 0)
        r = active_time(ae2->user) - active_time(ae1->user);

    return (r);
}


/*
 * list_who - list users online
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
list_who(int who_type)
{
    long itime;
    LINE tid, idle, namn;
    char *buf, *oldbuf;
    int nactive, nidle, i;

    struct ACTIVE_ENTRY
    *ae, ea;

    if ((ActiveFD = open_file(ACTIVE_FILE, 0)) == -1) {
        return -1;
    }
    if ((buf = read_file(ActiveFD)) == NULL) {
        return -1;
    }
    oldbuf = buf;

    if (close_file(ActiveFD) == -1) {
        return -1;
    }
    ActiveFD = -1;

    /* Old vilka-lista char *ptr;
     * 
     * output("\n%-25s %7s  %-12s %-8s  %s\n\n", MSG_NAME, MSG_TIME, MSG_WHEN,
     * MSG_ACT, MSG_FROM); while ((buf = get_active_entry(buf, &ae))) { if
     * (ae.avail) ptr = MSG_YES; else ptr = ""; if(output("%-25s %7ld  %-12s
     * %-6s  %s\n", user_name(ae.user, namn), active_time(ae.user),
     * time_string(ae.login_time, tid, 0), ptr, ae.from) == -1) break; }
     * output("\n"); */


    if (Old_who) {

        /* New vilka-lista (98-04-15, OR) */

        if (WHO_INTERNAL == who_type)
            output("\n%-25s %-11s %4s %4s   %s\n\n", MSG_NAME, MSG_WHEN,
                MSG_TIME, MSG_ACT, MSG_FROM);
        if (WHO_EXTERNAL == who_type)
            outputex("\n%-25s %-11s %4s %4s   %s\n\n", MSG_NAME, MSG_WHEN,
                MSG_TIME, MSG_ACT, MSG_FROM);
        while ((buf = get_active_entry(buf, &ea))) {
            if (!ea.avail) {
                user_name(ea.user, namn);
                namn[25] = 0;
            } else {
                namn[0] = '(';
                user_name(ea.user, namn + 1);
                namn[24] = 0;
                strcat(namn, ")");
            }
            itime = idle_time(ea.user);
            if (itime == 0)
                strcpy(idle, "    ");
            else
                sprintf(idle, "%4ld", itime);
            if (WHO_INTERNAL == who_type)
                if (output("%-25s %-11s %4ld %s  %s\n",
                        namn,
                        time_string(ea.login_time, tid, 0),
                        active_time(ea.user),
                        idle,
                        ea.from) == -1)
                    break;
            if (WHO_EXTERNAL == who_type)
                outputex("%-25s %-11s %4ld %s  %s\n",
                    namn,
                    time_string(ea.login_time, tid, 0),
                    active_time(ea.user),
                    idle,
                    ea.from);
        }
        if (WHO_INTERNAL == who_type)
            output("\n");
        if (WHO_EXTERNAL == who_type)
            outputex("\n");
    } else {
        nidle = 0;
        nactive = 0;
        while ((buf = get_active_entry(buf, &ea)))
            nactive++;

        ae = (struct ACTIVE_ENTRY *) malloc(nactive * sizeof(struct ACTIVE_ENTRY));

        buf = oldbuf;

        for (i = 0; i < nactive; i++) {
            buf = get_active_entry(buf, &(ae[i]));
            assert(buf);
        }

        qsort(ae, nactive, sizeof(struct ACTIVE_ENTRY), active_entry_cmp);

        if (WHO_INTERNAL == who_type)
            output("\n%-25s %-11s %4s %4s   %s\n\n", MSG_NAME, MSG_WHEN,
                MSG_TIME, MSG_ACT, MSG_FROM);
        if (WHO_EXTERNAL == who_type)
            outputex("\n%-25s %-11s %4s %4s   %s\n\n", MSG_NAME, MSG_WHEN,
                MSG_TIME, MSG_ACT, MSG_FROM);

        for (i = 0; i < nactive; i++) {
            if (!ae[i].avail) {
                user_name(ae[i].user, namn);
                namn[25] = 0;
            } else {
                namn[0] = '(';
                user_name(ae[i].user, namn + 1);
                namn[24] = 0;
                strcat(namn, ")");
            }
            itime = idle_time(ae[i].user);
            if (itime < IDLE_LIMIT)
                strcpy(idle, "    ");
            else {
                sprintf(idle, "%4ld", itime);
                nidle++;
            }
            if (WHO_INTERNAL == who_type)
                if (output("%-25s %-11s %4ld %s  %s\n",
                        namn,
                        time_string(ae[i].login_time, tid, 0),
                        active_time(ae[i].user),
                        idle,
                        ae[i].from) == -1)
                    break;
            if (WHO_EXTERNAL == who_type)
                outputex("%-25s %-11s %4ld %s  %s\n",
                    namn,
                    time_string(ae[i].login_time, tid, 0),
                    active_time(ae[i].user),
                    idle,
                    ae[i].from);
        }
        if (WHO_INTERNAL == who_type)
            output("\n");
        if (WHO_EXTERNAL == who_type)
            outputex("\n");
        free(ae);

        /* Added 99-01-28/ OR */

        if (WHO_INTERNAL == who_type) {
            output("Totalt %d inloggade, varav %d aktiva.\n", nactive, nactive - nidle);
            output("\n");
        }
        if (WHO_EXTERNAL == who_type) {
            outputex("Totalt %d inloggade, varav %d aktiva.\n", nactive, nactive - nidle);
            outputex("\n");
        }
    }

    free(oldbuf);
    return 0;
}
