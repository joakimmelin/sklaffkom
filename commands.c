/* commands.c */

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

#ifndef LOGTAG /* We set logtag here for nicer logs with easier greps */
#define LOGTAG "commands"
#endif

#include "sklaff.h"
#include "ext_globals.h"
#include <pwd.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/utsname.h> /* 2025-06-02 PL , used in new "Version" command */
#include <math.h>   /* for floor() in Swatch Internet Time  2025-09-10 PL */
#include <ctype.h>  /* isspace */
/* a bunch of new includes below for zork  2025-08-xx PL*/
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>
#include <errno.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>    /* strcasecmp */
#include <dirent.h> /* for zmodem uploads 2026-10-11 PL */
/*
 * cmd_sendbatch - send all texts in database format, zipped
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_sendbatch(char *args)
{
    LINE tmpdir, cwd, cmdline, source, answer;
    LONG_LINE dest, cname;
    char tmpline[512];
    int fd, fd2;
    long num;
    char *oldbuf, *buf, *nbuf;
    struct CONFS_ENTRY cse;
    struct UR_STACK *start, *ptr, *saved;
    sigset_t sigmask, oldsigmask;

    /* QWK handling variables */

#define LOCAL
#define MAX_USR  512
#define MAX_CNF  1024

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>

#define CFG_FILE "sq.cfg"
#define CTL_FILE "control.dat"
#define MSG2_FILE "messages.dat"
#define USR_FILE "user"
#define CNF_FILE "conf"
#define INF_FILE "info"
#define COPY "Produced by SQ version 0.30, Copyright 1994 by Daniel Gr|njord"
#define MAX_NAME 128

    FILE *fp, *cof, *mep, *msf;
    struct stat stbuf;
    LINE package;
    char sbuf[256], pdate[256], *ptr2, ch = 0;
    int usrc, cnfc, ssc, c, l, usr_find, to_find, msg_count = 0, blocks;
    FILE *nep;
    char filler[1], msint[4];
    int offset;
    long login, msg_size;
    long rem;
    struct {
        int uid;
        char *name;
    } ulst[MAX_USR];
    struct {
        int cid;
        char *name;
    } clst[MAX_CNF];
    struct {
        long number;
        int uid;
        time_t wtime;
        long comnum;
        int comcnf;
        int comuid;
        int lines;
        char user[MAX_NAME];
        char to[MAX_NAME];
        char subject[MAX_NAME];
    } txt;
    struct {
        char bbs[64];
        char adress[64];
        char phone[128];
        char sysop[128];
        char user[64];
    } info;
    struct tm tim;

    if (!ENABLE_QWK) {
        output("\n%s\n\n", MSG_QWK_OFF);
        return 0;
    }

    Change_prompt = 1;
    Change_msg = 1;
    set_avail(Uid, 1);

    output("\n%s", MSG_CRPACK);
    output("\n");
    fflush(stdout);

    snprintf(tmpdir, sizeof(tmpdir), "/tmp/%d", getpid());
    mkdir(tmpdir, 0777);
    if (getcwd(cwd, LINE_LEN) == NULL) {
    perror("getcwd"); /* Modified by PL 2025-07-25 to keep linux compiler happy */
    return 0;
    }
    if (chdir(tmpdir) == -1) {
    perror("chdir"); /* Modified by PL 2025-07-25 to keep linux compiler happy */
    return 0;
    }

    /* copy userlist */

    snprintf(dest, sizeof(dest), "%s/user", tmpdir);
    copy_file(USER_FILE, dest);

    /* copy infofile */

    snprintf(dest, sizeof(dest), "%s/info", tmpdir);
    if ((fd = open_file(dest, OPEN_CREATE | OPEN_QUIET)) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    nbuf = (char *) malloc(100000);
    memset(nbuf, 0, 100000);
    snprintf(nbuf, 100000, "%s\n%s\n%s\n%s\n%s\n",
        SKLAFF_ID, SKLAFF_LOC, SKLAFF_NUM,
        SKLAFF_SYSOP, user_name(Uid, cname));
    critical();
    if (write_file(fd, nbuf) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    if (close_file(fd) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    non_critical();

    /* copy custom conffile */

    strcpy(source, Home);
    strcat(source, CONFS_FILE);

    if ((fd = open_file(source, 0)) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        set_avail(Uid, 0);
        return -1;
    }
    oldbuf = buf;
    if (close_file(fd) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    snprintf(dest, sizeof(dest), "%s/conf", tmpdir);
    if ((fd2 = open_file(dest, OPEN_CREATE | OPEN_QUIET)) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    nbuf = (char *) malloc(100000);
    memset(nbuf, 0, 100000);

    while ((buf = get_confs_entry(buf, &cse)) != NULL) {
        free_confs_entry(&cse);
        conf_name(cse.num, cname);
        snprintf(tmpline, sizeof(tmpline), "%d:%s\n", cse.num, cname);
        strcat(nbuf, tmpline);
    }

    critical();
    if (write_file(fd2, nbuf) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    if (close_file(fd2) == -1) {
        set_avail(Uid, 0);
        return -1;
    }
    non_critical();

    /* the texts */

    start = NULL;
    buf = oldbuf;
    while ((buf = get_confs_entry(buf, &cse)) != NULL) {
        free_confs_entry(&cse);
        if (next_text(cse.num)) {
            output(".");
            fflush(stdout);
            snprintf(dest, sizeof(dest), "%s/%d", tmpdir, cse.num);
            if ((fd = open_file(dest, OPEN_CREATE | OPEN_QUIET)) == -1) {
                set_avail(Uid, 0);
                return -1;
            }
            lseek(fd, 0L, 0);
            while ((num = next_text(cse.num)) != 0) {
                if (cse.num > 0)
                    snprintf(cname, sizeof(cname), "%s/%d/%ld", SKLAFF_DB, cse.num, num);
                else
                    snprintf(cname, sizeof(cname), "%s/%ld", Mbox, num);
                if ((fd2 = open_file(cname, 0)) != -1) {
                    if ((nbuf = read_file(fd2)) == NULL) {
                        set_avail(Uid, 0);
                        return -1;
                    }
                    close_file(fd2);
                    if (write(fd, nbuf, strlen(nbuf)) == -1) {
                        set_avail(Uid, 0);
                        return -1;
                    }
                    if (write(fd, "\004\n", 2) == -1) {
                        set_avail(Uid, 0);
                        return -1;
                    }
                    free(nbuf);
                }
                if (start) {
                    saved = ptr;
                }
                ptr = (struct UR_STACK *) malloc(sizeof(struct UR_STACK));
                if (!start) {
                    start = ptr;
                } else {
                    saved->next = ptr;
                }
                ptr->num = num;
                ptr->conf = cse.num;
                ptr->next = NULL;
                mark_as_read(num, cse.num);
            }
        }
        close_file(fd);
    }
    free(oldbuf);

    /* unread all texts again */

    ptr = start;
    while (ptr) {
        mark_as_unread(ptr->num, ptr->conf);
        ptr = ptr->next;
    }

    /* QWK package handling by Daniel Gr|njord */

    /* Test if QWK-file already exists */

    snprintf(package, sizeof(package), "%d", getpid());
    strcpy(sbuf, package);
    strcat(sbuf, ".qwk");
    if ((fp = fopen(sbuf, "r")) != NULL) {
        output("%s already exists\n", sbuf);
        exit(1);
    }
    /* Get package date and time */

    if (stat(INF_FILE, &stbuf) == -1) {
        output("Unable to determine package time and date - package not found?\n");
        set_avail(Uid, 0);
        return -1;
    }
    tim = *localtime(&stbuf.st_mtime);  /* Need to set TZ? */
    snprintf(pdate, sizeof(pdate), "%.2d-%.2d-%.2d,%.2d:%.2d:%.2d",
        tim.tm_mon + 1, tim.tm_mday, tim.tm_year + 1900,
        tim.tm_hour, tim.tm_min, tim.tm_sec);

    /* Parse info file */

    if ((fp = fopen(INF_FILE, "rt")) == NULL) {
        output("Can't open %s\n", INF_FILE);
        set_avail(Uid, 0);
        return -1;
    }
    memset(info.bbs, 0, 64);
    if (fgets(info.bbs, 63, fp) == NULL) {
    perror("fgets info.bbs"); 		/* Linux compiler complained here and below (untested due to other errors - work in progress / TODO 2025-07-25, PL */
    fclose(fp);
    return 0;
    }
    memset(info.adress, 0, 64);
    if (fgets(info.adress, 63, fp) == NULL) {
    perror("fgets info.adress");	/* Modified on 2025-07-25, PL */
    fclose(fp);
    return 0;
    }
    memset(info.phone, 0, 128);
    if (fgets(info.phone, 127, fp) == NULL) {
    perror("fgets info.phone");		/* Modified on 2025-07-25, PL */
    fclose(fp);
    return 0;
    }
    memset(info.sysop, 0, 128);
    if (fgets(info.sysop, 127, fp) == NULL) {
    perror("fgets info.sysop");		/* Modified on 2025-07-25, PL */
    fclose(fp);
    return 0;
    }
    memset(info.user, 0, 64);
    if (fgets(info.user, 63, fp) == NULL) {
    perror("fgets info.user");		/* Modified on 2025-07-25, PL */
    fclose(fp);
    return 0;
    }   
    cnvnat(info.bbs, ch);
    cnvnat(info.adress, ch);
    cnvnat(info.phone, ch);
    cnvnat(info.sysop, ch);
    cnvnat(info.user, ch);
    fclose(fp);

    /* Parse user file */

    if ((fp = fopen(USR_FILE, "rt")) == NULL) {
        output("Can't open %s\n", USR_FILE);
        set_avail(Uid, 0);
        return -1;
    }
    usrc = 0;
    while (fgets(sbuf, 127, fp) != NULL) {
        if ((ulst[usrc].name = (char *) malloc(MAX_NAME)) == NULL) {
            output("Out of memory\n");
            exit(1);
        }
        ssc = sscanf(sbuf, "%d:%ld:%[^#\n]", &ulst[usrc].uid, &login,
            ulst[usrc].name);
        if (ssc != 3 || ssc == EOF) {
            output("Error while parsing %s\n", USR_FILE);
            set_avail(Uid, 0);
            return -1;
        }
        usrc++;
    }
    fclose(fp);

    /* Parse conf file */

    if ((fp = fopen(CNF_FILE, "rt")) == NULL) {
        output("Can't open %s\n", CNF_FILE);
        set_avail(Uid, 0);
        return -1;
    }
    cnfc = 0;
    while (fgets(sbuf, 127, fp) != NULL) {
        if ((clst[cnfc].name = (char *) malloc(MAX_NAME)) == NULL) {
            output("Out of memory\n");
            exit(1);
        }
        ssc = sscanf(sbuf, "%d:%[^#\n]", &clst[cnfc].cid, clst[cnfc].name);
        if (ssc != 2 || ssc == EOF) {
            output("Error while parsing %s\n", CNF_FILE);
            set_avail(Uid, 0);
            return -1;
        }
        cnvnat(clst[cnfc].name, ch);
        cnfc++;
    }
    fclose(fp);

    /* Create MESSAGES.DAT file */

    if ((mep = fopen(MSG2_FILE, "wt+")) == NULL) {
        output("Can't create %s\n", MSG2_FILE);
        set_avail(Uid, 0);
        return -1;
    }
    strcpy(sbuf, COPY);
    cnvnat(sbuf, ch);
    fprintf(mep, "%-128s", sbuf);

    for (c = 0; c < cnfc; c++) {
        snprintf(sbuf, sizeof(sbuf), "%d", clst[c].cid);
        if ((msf = fopen(sbuf, "rt")) != NULL) {
            if (clst[c].cid < 1000)
                snprintf(sbuf, sizeof(sbuf), "%03d.ndx", clst[c].cid);
            else
                snprintf(sbuf, sizeof(sbuf), "%04d.ndx", clst[c].cid);
            if ((nep = fopen(sbuf, "wt+")) == NULL) {
                output("Can't create %s\n", sbuf);
                set_avail(Uid, 0);
                return -1;
            }
            while (fgets(sbuf, 127, msf) != NULL) {
                /* Convert and write offset record */
                offset = (int) (ftell(mep) / 128L) + 1;
                int2ms(offset, msint);
                fwrite(msint, 4, 1, nep);       /* Rec pointer */
                filler[0] = 0;
                fwrite(&filler, 1, 1, nep);     /* Unused */
                ssc = sscanf(sbuf, "%ld:%d:%lld:%ld:%d:%d:%d",
                    &txt.number, &txt.uid,
                    (long long *) &txt.wtime, &txt.comnum, &txt.comcnf, &txt.comuid,
                    &txt.lines);
                if (ssc != 7 || ssc == EOF) {
                    output("Error while parsing %s\n", sbuf);
                    set_avail(Uid, 0);
                    return -1;
                }
                msg_count++;
                if (fgets(txt.subject, 127, msf) == NULL) {
                perror("fgets txt.subject"); /* 2025-07-25, PL (compiler was unhappy) */
                return 0;
                }
                txt.subject[strlen(txt.subject) - 1] = '\0';

                /* Get name of writer */

                if (txt.uid > 0) {
                    for (usr_find = 0; usr_find < usrc; usr_find++)
                        if (ulst[usr_find].uid == txt.uid) {
                            strcpy(txt.user, ulst[usr_find].name);
                            break;
                        }
                } else
                    while (fgets(sbuf, 255, msf) != NULL) {
                        txt.lines--;    /* Decrease lines... */
                        if (strncmp("From: ", sbuf, 6) == 0) {  /* Writer found */
                            ptr2 = &sbuf[6];
                            sbuf[strlen(sbuf) - 1] = '\0';
                            strcpy(txt.user, ptr2);
                        }
                        if (sbuf[0] == 0x0a)    /* End of header found */
                            break;
                    }

                /* Get name of the commented */

                if (txt.comnum > 0) {
                    if (txt.comuid > 0) {
                        for (to_find = 0; to_find < usrc; to_find++)
                            if (ulst[to_find].uid == txt.comuid) {
                                strcpy(txt.to, ulst[to_find].name);
                                break;
                            }
                    } else
                        strcpy(txt.to, "Unknown");
                } else
                    strcpy(txt.to, "All");

                /* Convert time */

                tim = *localtime(&txt.wtime);   /* Need to set TZ? */

                /* Write to MESSAGES.DAT file */

                if (clst[c].cid == 0)
                    fprintf(mep, "+");  /* Private */
                else
                    fprintf(mep, " ");  /* Public */
                fprintf(mep, "%-7ld", txt.number);      /* Text number */
                fprintf(mep, "%.2d-%.2d-%.2d", tim.tm_mon + 1, tim.tm_mday,
                    tim.tm_year);
                fprintf(mep, "%.2d:%.2d", tim.tm_hour, tim.tm_min);
                cnvnat(txt.to, ch);
                cnvnat(txt.user, ch);
                cnvnat(txt.subject, ch);
                fprintf(mep, "%-25.25s", txt.to);
                fprintf(mep, "%-25.25s", txt.user);
                fprintf(mep, "%-25.25s", txt.subject);
                fprintf(mep, "            ");   /* Password */
                if (txt.comcnf == 0)    /* If 0 com in cur cnf? */
                    fprintf(mep, "%-8ld", txt.comnum);  /* Comment in this cnf? */
                else
                    fprintf(mep, "0       ");   /* No comment or other cnf */
                rem = ftell(mep);       /* Remember position */
                fprintf(mep, "FILLER"); /* BLOCKS WRITTEN LATER */
                fprintf(mep, "\341");   /* Active text */
                fwrite(&clst[c].cid, 2, 1, mep);        /* Converence number */
                fprintf(mep, "   ");    /* Msg number & no tagline */

                /* Write text and filler */

                msg_size = 0L;
                for (l = 0; l < txt.lines; l++) {
                    if (fgets(sbuf, 127, msf) == NULL) { /* Get text */
    		    perror("fgets sbuf"); /* error checking 2025-07-25, PL */
  		    return 0;
		    }     
                    cnvnat(sbuf, ch);
                    sbuf[strlen(sbuf) - 1] = (char) 227;        /* Replace nl */
                    msg_size += fprintf(mep, "%s", sbuf);       /* Write text */
                }
                blocks = (int) (msg_size / 128L + (msg_size % 128L > 0)) + 1;
                l = (int) ((blocks - 1) * 128 - msg_size);
                while (l-- > 0)
                    fprintf(mep, " ");

                /* Write number of blocks */

                fseek(mep, rem, SEEK_SET);      /* Restore position */
                fprintf(mep, "%-6d", blocks);   /* Write blocks */
                fseek(mep, 0L, SEEK_END);

                /* Skip comments and EOT mark */

                while (fgets(sbuf, 127, msf) != NULL) {
                    if (sbuf[0] == 4)
                        break;
                }
            }
            fclose(msf);
            fclose(nep);
        }
    }
    fclose(mep);

    /* Create CONTROL.DAT file */
	printf("\n");
	printf("[DEBUG] Skapar control.dat...");
    if ((cof = fopen(CTL_FILE, "wt")) == NULL) {
        output("Can't create %s\n", CTL_FILE);
        set_avail(Uid, 0);
        return -1;
    }
    /* Write info to CONTROL.DAT file */

    fprintf(cof, "%s", info.bbs);
    fprintf(cof, "%s", info.adress);
    fprintf(cof, "%s", info.phone);
    fprintf(cof, "%s", info.sysop);
    fprintf(cof, "4711,SQ\n");  /* Mail door */
    fprintf(cof, "%s\n", pdate);/* Package date */
    fprintf(cof, "%s", info.user);
    fprintf(cof, "\n");         /* Blank */
    fprintf(cof, "0\n");        /* Zero */
    fprintf(cof, "%d\n", msg_count);    /* Messages in package */
    fprintf(cof, "%d\n", cnfc - 1);     /* Conferences minus 1 */

    /* Temporary solution due to bug in TC 2.01 */

    for (c = 0; c < cnfc; c++) {
        snprintf(sbuf, sizeof(sbuf), "%d\n%.13s\n", clst[c].cid, clst[c].name);
        fputs(sbuf, cof);
    }

    fclose(cof);

    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGNAL_NEW_TEXT);
    sigaddset(&sigmask, SIGNAL_NEW_MSG);
    sigprocmask(SIG_BLOCK, &sigmask, &oldsigmask);

    signal(SIGNAL_NEW_TEXT, SIG_IGN);
    signal(SIGNAL_NEW_MSG, SIG_IGN);

    /* Pack QWK-file */

    strcpy(sbuf, ZIP_BIN);

    if (ZIP_ARGS[0]) {
        strcat(sbuf, " ");
        strcat(sbuf, ZIP_ARGS);
    }

    strcat(sbuf, " ");
    strcat(sbuf, package);
    strcat(sbuf, ".qwk control.dat messages.dat *.ndx > /dev/null");
    if (system(sbuf) == -1) {
    perror("system"); /* PL 2025-07-25 */
    }

    /* Cleanup */

    unlink(USR_FILE);
    unlink(CNF_FILE);
    unlink(INF_FILE);
    unlink(CTL_FILE);
    unlink(MSG2_FILE);
    for (c = 0; c < cnfc; c++) {
        snprintf(sbuf, sizeof(sbuf), "%d", clst[c].cid);
        unlink(sbuf);
        if (clst[c].cid < 1000)
            snprintf(sbuf, sizeof(sbuf), "%03d.ndx", clst[c].cid);
        else
            snprintf(sbuf, sizeof(sbuf), "%04d.ndx", clst[c].cid);
        unlink(sbuf);
    }

    output("%s\n", MSG_FINPACK);

    snprintf(cmdline, sizeof(cmdline), "%d.qwk", getpid());

    if (!fork()) {
        char *args_exec[4];
        int i = 0;

        sig_reset();

        args_exec[i++] = (char *)LSZ_BIN;

        if (LSZ_ARGS[0])
            args_exec[i++] = (char *)LSZ_ARGS;

        args_exec[i++] = cmdline;
        args_exec[i] = NULL;

        execvp(LSZ_BIN, args_exec);

        _exit(127);
    } else {
        wait(NULL);
    }

    snprintf(cmdline, sizeof(cmdline), "%d.qwk", getpid());
    unlink(cmdline);
    if (chdir(cwd) == -1) {
    perror("chdir"); /* 2025-07-25 PL */
    }
    rmdir(tmpdir);

    signal(SIGNAL_NEW_TEXT, baffo);
    signal(SIGNAL_NEW_MSG, newmsg);
    sigprocmask(SIG_UNBLOCK, &oldsigmask, NULL);

    do {
        output("\n%s", MSG_URQ);
        input("", answer, 4, 0, 0, 0);
        down_string(answer);
    } while ((answer[0] != MSG_YESANSWER) && (answer[0] != 'n'));

    if (*answer && (answer[0] == MSG_YESANSWER)) {
        ptr = start;
        while (ptr) {
            mark_as_read(ptr->num, ptr->conf);
            ptr = ptr->next;
        }
    }
    ptr = start;
    while (ptr) {
        saved = ptr;
        ptr = ptr->next;
        free(saved);
    }
    output("\n");
    set_avail(Uid, 0);
    return 0;
}

/*
 * safe_str - returns a safe printable string
 * We need this for file descriptions to show
 * correctly on FreeBSD. PL 2025-07-26
 */ 
const char *
safe_str(const char *s)
{
    return (s && *s) ? s : "";
}

/*
 * rc_set_scalar - sets a single value in sklaffrc (2025-08-10 PL)
 * args: 
 * ret:
 */
int rc_set_scalar(int uid, const char *key, const char *value)
{
    char path[512], tmp[512], *buf = NULL, *newbuf = NULL;
    size_t blen = 0, klen, vlen;
    int fd = -1, rc = -1;

    if (!key || !*key || !value) return -1;
    klen = strlen(key);
    vlen = strlen(value);

    if (user_dir(uid, path) == NULL) return -1;          
    strncat(path, "/sklaffrc", sizeof(path)-strlen(path)-1); /* Bug fixed September 2025 PL */
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);

    /* read existing */
    fd = open_file(path, OPEN_QUIET);
    if (fd != -1) {
        buf = read_file(fd);
        close_file(fd);
    }
    if (!buf) {
        buf = strdup("");                                
        if (!buf) return -1;
    }
    blen = strlen(buf);

    /* find heading at start-of-line: "![Key]" */
    char heading[128];
    snprintf(heading, sizeof(heading), "![%s]", key);

    char *p = buf;
    char *hit = NULL;
    while ((p = strstr(p, heading))) {
        if (p == buf || p[-1] == '\n') { hit = p; break; }
        p += 2; 
    }

    if (hit) {
        /* replace the single value line following the heading */
        char *val_start = strchr(hit, '\n');            
        if (!val_start) val_start = buf + blen; else val_start++;
        char *val_end = val_start;
   
        while (*val_end && *val_end != '\n') val_end++;
   
        size_t prefix_len = (size_t)(val_start - buf);
        size_t suffix_len = blen - (size_t)(val_end - buf);
        size_t need = prefix_len + vlen + 1 /* \n */ + suffix_len + 1;

        newbuf = malloc(need);
        if (!newbuf) goto out;

        memcpy(newbuf, buf, prefix_len);
        memcpy(newbuf + prefix_len, value, vlen);
        newbuf[prefix_len + vlen] = '\n';
        memcpy(newbuf + prefix_len + vlen + 1, val_end, suffix_len);
        newbuf[need - 1] = '\0';
    } else {
        /* append at end; ensure file ends with a newline */
        int need_nl = (blen > 0 && buf[blen-1] != '\n') ? 1 : 0;
        size_t add_len = (need_nl ? 1 : 0) + 2 + 1 + klen + 1 + 1 + vlen + 1;
        /* "\n" + "![" + key + "]" + "\n" + value + "\n" */
        size_t need = blen + add_len + 1;

        newbuf = malloc(need);
        if (!newbuf) goto out;

        memcpy(newbuf, buf, blen);
        size_t o = blen;
        if (need_nl) newbuf[o++] = '\n';
        newbuf[o++] = '!';
        newbuf[o++] = '[';
        memcpy(newbuf + o, key, klen); o += klen;
        newbuf[o++] = ']';
        newbuf[o++] = '\n';
        memcpy(newbuf + o, value, vlen); o += vlen;
        newbuf[o++] = '\n';
        newbuf[o] = '\0';
    }
    {
        int tfd = create_file(tmp);
        if (tfd == -1) goto out;
        critical();
        if (write_file(tfd, newbuf) == -1) { close_file(tfd); non_critical(); newbuf = NULL; goto out; }
        close_file(tfd);
	newbuf = NULL; 
        if (rename(tmp, path) == -1) { /* POSIX-safe; Linux/FreeBSD */
            unlink(tmp);
            non_critical();
            goto out;
        }
        non_critical();
    }
    rc = 0;

out:
    if (buf) free(buf);
    if (newbuf) free(newbuf);
    return rc;
}



/*
 * cmd_help - list all commands, grouped by category
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

struct cmd_help_group {
    char group;
    const char *title;
};

static const struct cmd_help_group Cmd_help_groups[] = {
    { 'T', MSG_CMDGROUP_T },
    { 'C', MSG_CMDGROUP_C },
    { 'F', MSG_CMDGROUP_F },
    { 'M', MSG_CMDGROUP_M },
    { 'P', MSG_CMDGROUP_P },
    { 'I', MSG_CMDGROUP_I },
    { 'X', MSG_CMDGROUP_X },
    { 'A', MSG_CMDGROUP_A },
    { 'O', MSG_CMDGROUP_O },
    { 'Y', MSG_CMDGROUP_Y }
};


/*
 * Match a parse entry against a help group.
 *
 * Unknown or missing groups are displayed under Other. This is
 * intentional: a typo in parse.swe/parse.eng must never make a
 * command disappear from "List commands".
 */
static int
cmd_help_group_match(char entry_group, char display_group)
{
    if (display_group != 'O')
        return entry_group == display_group;

    if (entry_group == 'O' || entry_group == '\0')
        return 1;

    if (strchr("TCFMPIXAOY", entry_group) == NULL)
        return 1;

    return 0;
}


int
cmd_help(char *args)
{
    int i, g;
    int found;
    size_t len;
    char underline[80];

    output("\n%s\n\n", MSG_LISTCOM);

    for (g = 0;
         g < (int)(sizeof(Cmd_help_groups) /
                   sizeof(Cmd_help_groups[0]));
         g++) {

        /*
         * Do not display empty groups.
         */
        found = 0;

        for (i = 0; Par_ent[i].func[0] != '\0'; i++) {
            if (cmd_help_group_match(Par_ent[i].group,
                                     Cmd_help_groups[g].group)) {
                found = 1;
                break;
            }
        }

        if (!found)
            continue;

        /*
         * Build an underline matching the heading length.
         */
        len = strlen(Cmd_help_groups[g].title);

        if (len >= sizeof(underline))
            len = sizeof(underline) - 1;

        memset(underline, '-', len);
        underline[len] = '\0';

        if (output("%s\n%s\n\n",
                   Cmd_help_groups[g].title,
                   underline) == -1)
            goto out;

        /*
         * Preserve the ordering from the parse file within
         * each category.
         */
        for (i = 0; Par_ent[i].func[0] != '\0'; i++) {
            if (!cmd_help_group_match(Par_ent[i].group,
                                      Cmd_help_groups[g].group))
                continue;

            if (output("%s\n    %s\n\n",
                       Par_ent[i].cmd,
                       Par_ent[i].help) == -1)
                goto out;
        }
    }

out:
    output("\n");
    return 0;
}
/*
 * cmd_where - show current conf and number of unread texts
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_where(char *args)
{
    LINE confname;
    int left;

    conf_name(Current_conf, confname);

    output_ansi_fmt("\n%s " BR_YELLOW "%s\n" DOT,
        "\n%s %s\n", MSG_WHERE2, confname);

    left = num_unread(Uid, Current_conf,
        last_text(Current_conf, Uid));

    if (left == 0) {
        output("%s %s\n\n", MSG_HOWMANY, MSG_NOUNREAD);
    } else if (left == 1) {
        output("%s %s\n\n", MSG_HOWMANY, MSG_ONEUNREAD);
    } else {
        output_ansi_fmt("%s " CYAN "%d" DOT " %s\n\n",
            "%s %d %s\n\n",
            MSG_HOWMANY, left, MSG_UNREADTEXTS);
    }

    return 0;
}

/* Subscribe without running conference-name expansion a second time. */
static int subscribe_conf_num(int conf, const char *confname);

/*
 * cmd_change_conf - change conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_change_conf(char *args)
{
    char *newname;
    int conf;
    LINE answer;

    if (*args) {
        newname = expand_name(args, CONF, 0, NULL);

        if (newname) {
            conf = conf_num(newname);
            if (!member_of(Uid, conf)) {
                output("\n%s %s? ", MSG_JOIN, newname);
                input(MSG_YES, answer, 4, 0, 0, 0);
                down_string(answer);
                if (*answer && (answer[0] == MSG_YESANSWER)) {
                    /*
                     * newname has already been resolved by expand_name().
                     * Subscribe by conference number so an exact name that
                     * is also a prefix of another conference is not expanded
                     * a second time.
                     *
                     * modified on 2026-08-09, PL
                     */
                    if (subscribe_conf_num(conf, newname) == -1)
                        return -1;
                } else {
                    output("\n");
                    return 0;
                }
            }
            if (member_of(Uid, conf)) {
                set_conf(conf);
                cmd_where(args);
                clear_comment();
                Current_text = last_text(Current_conf, Uid);
                Last_text = Current_text;
            }
        }
    } else
        output("\n%s\n\n", MSG_NOCONFNAME);
    return 0;
}

/*
 * cmd_display_time - display current time
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 *
 * Upgraded on 2025-08-15 by PL:
 * - Friendly Swedish timestamp and login duration
 * - Nerdy @beat messages (Swatch Internet Time)
 * - Random tip from SKLAFFDIR "/etc/strings"
 */
 
 int
cmd_display_time(char *args)
{
    char *tip = NULL;
    char linebuf[512];
    FILE *fp = NULL;
    int linecount = 0;
    int chosen = 0;
    int current = 0;
    int beats = 0;
    double se_pct;
    long at;
    long bmt_secs;
    long se_secs;
    time_t now;
    struct tm ltm = {0};
    struct tm *gmt;

    (void)args;

    now = time(NULL);

    /* Local time according to /etc/localtime. */
    get_wallclock_localtime(&now, &ltm);

    /* UTC is used when calculating Swatch Internet Time. */
    gmt = gmtime(&now);

    at = active_time(Uid);

    /*
     * Swatch Internet Time uses Biel Mean Time:
     * UTC+1 without daylight-saving time.
     */
    if (gmt != NULL) {
        bmt_secs =
            (((gmt->tm_hour + 1) % 24) * 3600L) +
            (gmt->tm_min * 60L) +
            gmt->tm_sec;

        /* One beat is 86.4 seconds. */
        beats = (int)floor(bmt_secs / 86.4);

        if (beats >= 1000)
            beats = 0;
    }

    /* Percentage of the local Swedish day that has elapsed. */
    se_secs =
        ltm.tm_hour * 3600L +
        ltm.tm_min * 60L +
        ltm.tm_sec;

    se_pct = (se_secs / 86400.0) * 100.0;

    output_ansi_fmt(
        "\n" WHITE "%s " CYAN "%02d:%02d" WHITE " %s "
        CYAN "%d" WHITE " %s " CYAN "%d" WHITE ",%s " RESET,
        "\n%s %02d:%02d %s %d %s %d,%s ",
        MSG_DISPTIME,
        ltm.tm_hour,
        ltm.tm_min,
        MSG_IT,
        ltm.tm_mday,
        month_name(ltm.tm_mon),
        1900 + ltm.tm_year,
        MSG_DISPTIME2);

    if (at == 1) {
        output_ansi_fmt(
            WHITE "%s" RESET,
            "%s",
            MSG_ONEMIN);
    } else {
        output_ansi_fmt(
            CYAN "%ld" WHITE " %s" RESET,
            "%ld %s",
            at,
            MSG_MINUTES);
    }

    output("\n");

    output_ansi_fmt(
        WHITE "%s" CYAN "(@%03d)" WHITE ", %s "
        CYAN "%.1f%%" WHITE " %s" RESET "\n",
        "%s(@%03d), %s %.1f%% %s\n",
        MSG_BEATS1,
        beats,
        MSG_BEATS2,
        se_pct,
        MSG_BEATS3);

    fp = fopen(SKLAFFDIR "/etc/strings", "r");
    if (fp != NULL) {
        while (fgets(linebuf, sizeof(linebuf), fp) != NULL) {
            if (linebuf[0] == '#' ||
                linebuf[0] == '\n' ||
                linebuf[0] == '\r')
                continue;

            linecount++;
        }

        if (linecount > 0) {
            rewind(fp);
            chosen = rand() % linecount;

            while (fgets(linebuf, sizeof(linebuf), fp) != NULL) {
                if (linebuf[0] == '#' ||
                    linebuf[0] == '\n' ||
                    linebuf[0] == '\r')
                    continue;

                if (current == chosen) {
                    chomp(linebuf);
                    tip = strdup(linebuf);
                    break;
                }

                current++;
            }
        }

        fclose(fp);
    }

    if (tip) {
        output_ansi_fmt(
            "\n" PURPLE "%s" RESET "\n",
            "\n%s\n",
            tip);

        free(tip);
    }

    output("\n");

    return 0;
}


/*
int
cmd_display_time(char *args)
{
    LINE tmp_str;
    long at;
    time_t now;
    struct tm *gmt;
    int tbeat;

    now = time(0);
    at = active_time(Uid);
*/
    /* Time beats */
/*
    gmt = gmtime(&now);
    tbeat = ((gmt->tm_hour + 1) % 24) * 3600 / 86.4 + gmt->tm_min * 60 / 86.4 + gmt->tm_sec / 86.4;

    output("\n%s (@%03d)\n%s ", time_string(now, tmp_str, 1), tbeat, MSG_ACTIVE);
    if (at == 1)
        output("%s", MSG_ONEMIN);
    else
        output("%ld %s", at, MSG_MINUTES);
    output("\n\n");

    return 0;
}

*/
/*
 * cmd_end_session - end session for user
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_end_session(char *args)
{
    if (args && *args) {
        output("\n%s\n\n", MSG_NOARG);
    } else {
        End_sklaff = 1;
    }
    return 0;
}

/*
 * cmd_restart - restarts session
 * args: user arguments (args)
 * ret: ok (0)
 */

int
cmd_restart(char *args)
{
    if (args && *args) {
        output("\n%s\n\n", MSG_NOARG);
    } else {
        debuglog("Restart command issued by user", 1);  /* modified on 2025-09-25, PL */
        End_sklaff = 1;
        restart = 1;
    }
    return 0;
}

/*
 * cmd_list_users - list all users
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_users(char *args)
{
    list_user(1, 0, 0);
    return 0;
}

/*
 * cmd_list_last - list last logined users
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_last(char *args)
{
    list_user(2, 0, 0);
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
 * cmd_who - list users online
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_who(char *args)
{
    long itime;
    LINE tid, idle, namn;
    char *buf, *oldbuf;
    int nactive, nidle, i;


    struct ACTIVE_ENTRY
    *ae, ea;

    return (list_who(WHO_INTERNAL));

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

        output("\n%-25s %-11s %4s %4s   %s\n\n", MSG_NAME, MSG_WHEN,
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
                snprintf(idle, sizeof(idle), "%4ld", itime);
            if (output("%-25s %-11s %4ld %s  %s\n",
                    namn,
                    time_string(ea.login_time, tid, 0),
                    active_time(ea.user),
                    idle,
                    ea.from) == -1)
                break;
        }
        output("\n");
    } else {
        nidle = 0;
        nactive = 0;
        while ((buf = get_active_entry(buf, &ea)))
            nactive++;

        ae = (struct ACTIVE_ENTRY *) malloc(nactive * sizeof(struct ACTIVE_ENTRY));

        buf = oldbuf;

        i = 0;
        while ((buf = get_active_entry(buf, &(ae[i]))))
            i++;

        qsort(ae, nactive, sizeof(struct ACTIVE_ENTRY), active_entry_cmp);

        output("\n%-25s %-11s %4s %4s   %s\n\n", MSG_NAME, MSG_WHEN,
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
                snprintf(idle, sizeof(idle), "%4ld", itime);
                nidle++;
            }
            if (output("%-25s %-11s %4ld %s  %s\n",
                    namn,
                    time_string(ae[i].login_time, tid, 0),
                    active_time(ae[i].user),
                    idle,
                    ae[i].from) == -1)
                break;
        }
        output("\n");
        free(ae);

        /* Added 99-01-28/ OR */

        output("Totalt %d inloggade, varav %d aktiva.\n", nactive, nactive - nidle);
        output("\n");
    }

    free(oldbuf);
    return 0;
}

/*
 * cmd_list_confs - list all conferences
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_confs(char *args)
{
    return (list_confs(Uid, 1));
}

/*
 * cmd_list_news - list unread texts for user
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_news(char *args)
{
    int uid;
    char *username;

    if (strlen(args) == 0) {
        uid = Uid;
    } else {
        username = expand_name(args, USER, 0, NULL);
        if (!username) {
            return 0;
        }
        uid = user_uid(username);
    }
    return (list_news(uid));
}


/*
 * cmd_list_rights - list rights for conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_rights(char *args)
{
    int count, x, confnum;
    struct UEL *ue_list, *top;
    struct UEN *namelist, *topname;
    struct USER_LIST *ul, *utop;
    char *confname;
    LINE username;
    struct CONF_ENTRY *ce;

    if (*args && args) {
        confname = expand_name(args, CONF, 0, NULL);
        if (!confname) {
            return 0;
        } else {
            confnum = conf_num(confname);
        }
    } else {
        confnum = Current_conf;
    }

    if (!confnum) {
        output("\n%s\n\n", MSG_RIGHTMAIL);
        return 0;
    }
    ul = get_confrc_struct(confnum);
    ce = get_conf_struct(confnum);

    if (conf_access_type(ce->type) == OPEN_CONF) {
        output("\n%s %s:\n\n", MSG_NORIGHTS, ce->name);
    } else {
        output("\n%s %s:\n\n", MSG_YESRIGHTS, ce->name);
        user_name(ce->creator, username);
        output("%s%s\n", username, MSG_CREATOR);
    }

    utop = ul;
    ue_list = NULL;
    top = NULL;
    count = 0;
    while (ul) {
        if (ue_list) {
            ue_list->next = (struct UEL *) malloc
                (sizeof(struct UEL) + 1);
            if (ue_list->next == NULL) {
                sys_error("list_user", 1, "malloc");
                return -1;
            }
            ue_list = ue_list->next;
            user_name(ul->num, ue_list->ue.name);
            ue_list->next = NULL;
        } else {
            ue_list = (struct UEL *) malloc
                (sizeof(struct UEL) + 1);
            if (ue_list == NULL) {
                sys_error("list_user", 1, "malloc");
                return -1;
            }
            top = ue_list;
            user_name(ul->num, ue_list->ue.name);
            ue_list->next = NULL;
        }
        ul = ul->next;
        count++;
    }
    free_userlist(utop);
    namelist = sort_user(top, count);
    if (namelist) {
        topname = namelist;
        for (x = 0; x < count; x++) {
            output("%s\n", namelist->name);
            namelist++;
        }
        free(topname);
    }
    output("\n");
    return 0;
}

static int
conf_transport_from_char(int c)
{
    if (c == MSG_CONFNEWS)
        return NEWS_CONF;

    if (c == MSG_CONFFTN)
        return FTN_CONF;

    return OPEN_CONF;
}


static int
conf_transport_to_char(int transport)
{
    if (transport == NEWS_CONF)
        return MSG_CONFNEWS;

    if (transport == FTN_CONF)
        return MSG_CONFFTN;

    return MSG_CONFLOCAL;
}


static int
conf_access_from_char(int c)
{
    if (c == MSG_CONFCLOSED)
        return CLOSED_CONF;

    if (c == MSG_CONFSECRET)
        return SECRET_CONF;

    return OPEN_CONF;
}


static int
conf_access_to_char(int access)
{
    if (access == CLOSED_CONF)
        return MSG_CONFCLOSED;

    if (access == SECRET_CONF)
        return MSG_CONFSECRET;

    return MSG_CONFOPEN;
}


static int
prompt_conf_transport(int current_transport)
{
    LINE interact;
    char def[2];

    def[0] = (char)conf_transport_to_char(current_transport);
    def[1] = '\0';

    output(MSG_CONFTPROMPT);
    input(def, interact, LINE_LEN, 0, 0, 0);
    down_string(interact);

    if (*interact == '\0')
        return current_transport;

    return conf_transport_from_char((unsigned char)interact[0]);
}


static int
prompt_conf_access(int current_access)
{
    LINE interact;
    char def[2];

    def[0] = (char)conf_access_to_char(current_access);
    def[1] = '\0';

    output(MSG_CONFACCESSPROMPT);
    input(def, interact, LINE_LEN, 0, 0, 0);
    down_string(interact);

    if (*interact == '\0')
        return current_access;

    return conf_access_from_char((unsigned char)interact[0]);
}


static int
prompt_conf_type(int current_type)
{
    int transport;
    int access;
    int type;

    transport = conf_transport_type(current_type);
    access = conf_access_type(current_type);

    if (transport < 0)
        transport = OPEN_CONF;

    if (access < 0)
        access = OPEN_CONF;

    transport = prompt_conf_transport(transport);
    access = prompt_conf_access(access);

    type = conf_make_type(transport, access);

    if (type < 0)
        return OPEN_CONF;

    return type;
}


static int
prompt_ftnconf(struct CONF_FTN_CONFIG *fc)
{
    LINE answer;

    if (fc == NULL)
        return -1;

    for (;;) {
        output(MSG_FTNDOMAIN);
        input(fc->domain, answer, LINE_LEN, 0, 0, 0);
        ltrim(answer);
        rtrim(answer);

        if (*answer != '\0') {
            strlcpy(fc->domain, answer, sizeof(fc->domain));
            break;
        }

        output("\n%s\n", MSG_FTNFIELDREQ);
    }

    for (;;) {
        output(MSG_FTNTAG);
        input(fc->tag, answer, LINE_LEN, 0, 0, 0);
        ltrim(answer);
        rtrim(answer);

        if (*answer != '\0') {
            strlcpy(fc->tag, answer, sizeof(fc->tag));
            break;
        }

        output("\n%s\n", MSG_FTNFIELDREQ);
    }

    return 0;
}

/*
 * cmd_create_conf - create new conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_create_conf(char *args)
{
    int fd, fd2, conf_type, confnum, i;
    char *buf, *oldbuf, *nbuf, *tmp;
    LINE confname, confdesc, newname;
    LONG_LINE tmpbuf;
    struct CONF_ENTRY ce;
    struct CONF_FTN_CONFIG ftnconf;

    conf_type = OPEN_CONF;
    strlcpy(confname, args, sizeof(confname)); /* modified on 2026-06-08, PL */

    output("\n");

    if (*confname == '\0') {
        output(MSG_CNAMEASK);
        input("", confname, LINE_LEN, 0, 0, 0);
    }

    ltrim(confname);

    if (conf_num(confname) > 0) {
        output("%s\n\n", MSG_ERRCNAME);
        return 0;
    }

    if (*confname != '\0') {

        /*
         * Optional conference description.
         *
         * Keep this consistent with cmd_mod_conf(): descriptions
         * are limited to 80 characters and trailing whitespace is
         * removed.  An empty description is simply not stored.
         */
        output(MSG_CONFDESCPROMPT);
        input("", confdesc, 80, 0, 0, 0);
        rtrim(confdesc);

        /*
         * Conference type.
         */
        conf_type = prompt_conf_type(OPEN_CONF);

        /*
         * FTN configuration is collected before anything is written.
         */
        if (conf_is_ftn(conf_type)) {
            conf_init_ftnconf(&ftnconf);

            if (prompt_ftnconf(&ftnconf) != 0)
                return -1;
        }

        if ((fd = open_file(CONF_FILE, 0)) == -1) {
            return -1;
        }

        if ((buf = read_file(fd)) == NULL) {
            return -1;
        }

        oldbuf = buf;
        ce.num = 0;

        for (;;) {
            confnum = ce.num;
            buf = get_conf_entry(buf, &ce);

            if (buf == NULL)
                break;
        }

        if (conf_is_news(conf_type))
            ce.life = EXP_DEF_NEWS;
        else if (conf_is_ftn(conf_type))
            ce.life = EXP_DEF_FTN;
        else
            ce.life = EXP_DEF;

        ce.num = confnum + 1;
        ce.last_text = 0;
        ce.creator = Uid;
        ce.type = conf_type;
        ce.time = time(0);
        ce.comconf = 0;
        strlcpy(ce.name, confname, sizeof(ce.name)); /* modified on 2026-06-08, PL */

        tmp = stringify_conf_struct(&ce, tmpbuf);

        i = strlen(oldbuf) + strlen(tmp) + 1;
        nbuf = (char *)malloc(i);

        if (nbuf == NULL) {
            free(oldbuf);
            close_file(fd);
            return -1;
        }

        memset(nbuf, 0, i);
        strcpy(nbuf, oldbuf);
        strcat(nbuf, tmp);

        critical();

        if (write_file(fd, nbuf) == -1) {
            return -1;
        }

        if (close_file(fd) == -1) {
            return -1;
        }

        snprintf(newname, sizeof(newname), "%s/%d",
            SKLAFF_DB, ce.num);
        mkdir(newname, NEW_DIR_MODE);

        snprintf(newname, sizeof(newname), "%s/%d",
            FILE_DB, ce.num);
        mkdir(newname, NEW_DIR_MODE);

        snprintf(newname, sizeof(newname), "%s/%d%s",
            SKLAFF_DB, ce.num, CONFRC_FILE); /* modified on 2026-06-08, PL */

        if ((fd2 = open_file(newname, OPEN_CREATE | OPEN_QUIET)) == -1) {
            return -1;
        }

        if (close_file(fd2) == -1) {
            return -1;
        }

        non_critical();

        /*
         * Store the optional conference description now that the
         * conference directory exists.
         */
        if (*confdesc != '\0') {
            if (write_confxtra_section(ce.num, "desc", confdesc) != 0) {
                output("\n" MSG_DESCERROR02 "\n\n");
                return -1;
            }
        }

        /*
         * Store FTN configuration for FTN conferences.
         */
        if (conf_is_ftn(conf_type)) {
            if (conf_write_ftnconf(ce.num, &ftnconf) != 0) {
                dlog(2,
                    "cmd_create_conf: could not write ftnconf for conference %d",
                    ce.num);
                return -1;
            }
        }

        free(oldbuf);

        output("\n%s %s %s\n",
            MSG_CONFNAME, confname, MSG_CREATED2);

        /*
         * ce.num is already the exact conference just created. Avoid
         * sending its name through expand_name() again in cmd_subscribe().
         *
         * modified on 2026-08-09, PL
         */
        if (subscribe_conf_num(ce.num, confname) == -1)
            return -1;

    } else {
        output("\n%s\n\n", MSG_NOCONFNAME);
    }

    return 0;
}

/*
 * subscribe_conf_num - subscribe to an already resolved conference
 * args: conference number and display name
 * ret: ok (0) or error (-1)
 */

static int
subscribe_conf_num(int conf, const char *confname)
{
    LINE userstr, confsname;
    char *buf, *nbuf;
    int fd2, right, i;
    long first;
    struct USER_LIST *ul;
    struct CONF_ENTRY *ce;

    Change_prompt = 1;

    if (member_of(Uid, conf)) {
        output("\n%s\n\n", MSG_ALREADYSUB);
        return 0;
    }

    ul = get_confrc_struct(conf);
    ce = get_conf_struct(conf);
    right = conf_right(ul, Uid, ce->type, ce->creator);
    free_userlist(ul);

    if (right != 0) {
        output("\n%s\n\n", MSG_NOTALLOW);
        return 0;
    }

    strcpy(confsname, Home);
    strcat(confsname, CONFS_FILE);

    if ((fd2 = open_file(confsname, 0)) == -1)
        return -1;

    if ((buf = read_file(fd2)) == NULL)
        return -1;

    i = strlen(buf) + LINE_LEN + 1;
    nbuf = (char *) malloc(i);
    if (!nbuf) {
        free(buf);
        sys_error("subscribe_conf_num", 1, "malloc");
        return -1;
    }

    memset(nbuf, 0, i);
    strcpy(nbuf, buf);
    free(buf);

    first = first_text(conf, Uid);
    if (first > 1) {
        snprintf(userstr, sizeof(userstr), "%d:1-%ld\n", conf,
            (first - 1));
    } else {
        snprintf(userstr, sizeof(userstr), "%d:\n", conf);
    }
    strcat(nbuf, userstr);

    critical();
    if (write_file(fd2, nbuf) == -1)
        return -1;
    if (close_file(fd2) == -1)
        return -1;
    non_critical();

    output("\n%s %s.\n\n", MSG_SUBOK, confname);
    return 0;
}

/*
 * cmd_subscribe - subscribe to a conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_subscribe(char *args)
{
    LINE confname;
    char *exp_confname;
    int conf;

    Change_prompt = 1;

    if (args && *args) {
        strcpy(confname, args);
    } else {
        output("\n%s\n\n", MSG_NOCONFNAME);
        return 0;
    }

    /*
     * The interactive command keeps normal KOM-style abbreviation and
     * ambiguity handling.  Once resolved, the helper works only with the
     * exact conference number.
     */
    exp_confname = expand_name(confname, UNSUBSCRIBED, 0, NULL);
    if (!exp_confname)
        return 0;

    conf = conf_num(exp_confname);
    return subscribe_conf_num(conf, exp_confname);
}

/*
 * unsubscribe_conf_num - unsubscribe from an already resolved conference
 * args: conference number and command arguments for cmd_where()
 * ret: ok (0) or error (-1)
 */

static int
unsubscribe_conf_num(int conf, char *where_args)
{
    LINE confsname, confname;
    char *buf, *nbuf, *oldbuf, *tmpbuf;
    int fd, i;
    struct CONFS_ENTRY ce;

    if (conf <= 0) {
        output("\n%s\n\n", MSG_NOUSUBMAIL);
        return 0;
    }

    if (!member_of(Uid, conf)) {
        output("\n%s\n\n", MSG_NOSUB);
        return 0;
    }

    strcpy(confsname, Home);
    strcat(confsname, CONFS_FILE);

    if ((fd = open_file(confsname, 0)) == -1)
        return -1;

    if ((buf = read_file(fd)) == NULL) {
        close_file(fd);
        return -1;
    }

    oldbuf = buf;

    i = strlen(buf) + 1;
    nbuf = (char *) malloc(i);
    if (!nbuf) {
        free(oldbuf);
        close_file(fd);
        sys_error("unsubscribe_conf_num", 1, "malloc");
        return -1;
    }
    memset(nbuf, 0, i);

    ce.num = -1;
    while (buf != NULL) {
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        if (ce.num == conf)
            break;
    }

    if (ce.num != conf) {
        free(nbuf);
        free(oldbuf);
        close_file(fd);
        return -1;
    }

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
    strcat(nbuf, buf);

    critical();
    if (write_file(fd, nbuf) == -1) {
        free(oldbuf);
        close_file(fd);
        non_critical();
        return -1;
    }

    free(oldbuf);

    if (close_file(fd) == -1) {
        non_critical();
        return -1;
    }
    non_critical();

    conf_name(conf, confname);
    output("\n%s %s.\n", MSG_USUBOK, confname);

    if (conf == Current_conf) {
        set_conf(0);
        clear_comment();
        cmd_where(where_args);
    } else {
        output("\n");
    }

    return 0;
}

/*
 * cmd_unsubscribe - unsubscribe to a conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_unsubscribe(char *args)
{
    LINE confname;
    char *exp_confname;
    int conf;

    if (args && *args) {
        strcpy(confname, args);
    } else {
        output("\n%s\n\n", MSG_NOCONFNAME);
        return 0;
    }

    exp_confname = expand_name(confname,
        SUBSCRIBED | ALSOERASED, 0, NULL);
    if (!exp_confname)
        return 0;

    conf = conf_num(exp_confname);
    return unsubscribe_conf_num(conf, args);
}

/*
 * cmd_add_rights - add rights for user in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_add_rights(char *args)
{
    char *user, *buf, *nbuf;
    LINE confrcfile, newuid;
    int unum, fd, i;
    struct USER_LIST *saved, *ul;
    struct CONF_ENTRY *ce;

    if (Current_conf == 0) {
        output("\n%s\n\n", MSG_NOADDMAIL);
        return 0;
    }
    if (args && (*args != '\0')) {
        user = expand_name(args, USER, 0, NULL);
        if (user && (*user != '\0')) {
            unum = user_uid(user);
            ce = get_conf_struct(Current_conf);
            if (ce->creator == Uid) {
                ul = get_confrc_struct(Current_conf);
                saved = ul;
                snprintf(confrcfile, sizeof(confrcfile), "%s/%d%s", SKLAFF_DB,
                    Current_conf, CONFRC_FILE);
                if ((fd = open_file(confrcfile, 0)) == -1)
                    return -1;
                if ((buf = read_file(fd)) == NULL)
                    return -1;
                if (conf_right(ul, unum, ce->type, ce->creator) > 0) {
                    i = strlen(buf) + 20;
                    if ((nbuf = (char *) malloc(i)) == NULL)
                        return -1;
                    memset(nbuf, 0, i);
                    if (conf_access_type(ce->type) != OPEN_CONF) {
                        snprintf(newuid, sizeof(newuid), "%d\n", unum);
                        strcpy(nbuf, buf);
                        strcat(nbuf, newuid);
                    } else {
                        while (ul) {
                            if (ul->num != unum) {
                                snprintf(newuid, sizeof(newuid), "%d\n", ul->num);
                                strcat(nbuf, newuid);
                            }
                            ul = ul->next;
                        }
                    }
                    critical();
                    if (write_file(fd, nbuf) == -1)
                        return -1;
                    free(buf);
                    output("\n%s %s.\n\n", MSG_ADDRIGHTOK, user);
                } else
                    output("\n%s\n\n", MSG_ALREADYRIG);
                if (close_file(fd) == -1)
                    return -1;
                free_userlist(saved);
                non_critical();
            } else
                output("\n%s\n\n", MSG_RIGHTCREATE);
        }
    } else
        output("\n%s\n\n", MSG_NONAME);
    return 0;
}

/*
 * cmd_sub_rights - remove rights for user in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_sub_rights(char *args)
{
    char *user, *buf, *nbuf;
    struct USER_LIST *saved;
    LINE confrcfile, newuid;
    int unum, fd, i;
    struct USER_LIST *ul;
    struct CONF_ENTRY *ce;

    if (Current_conf == 0) {
        output("\n%s\n\n", MSG_NOSUBMAIL);
        return 0;
    }
    if (args && (*args != '\0')) {
        user = expand_name(args, USER, 0, NULL);
        if (user && (*user != '\0')) {
            unum = user_uid(user);
            ce = get_conf_struct(Current_conf);
            if (ce->creator == Uid) {
                if (ce->creator != unum) {
                    ul = get_confrc_struct(Current_conf);
                    saved = ul;
                    snprintf(confrcfile, sizeof(confrcfile), "%s/%d%s", SKLAFF_DB,
                        Current_conf, CONFRC_FILE);
                    if ((fd = open_file(confrcfile, 0)) == -1)
                        return -1;
                    if ((buf = read_file(fd)) == NULL)
                        return -1;
                    if (conf_right(ul, unum, ce->type, ce->creator) == 0) {
                        if ((buf = read_file(fd)) == NULL)
                            return -1;
                        i = strlen(buf) + 20;
                        if ((nbuf = (char *) malloc(i)) == NULL)
                            return -1;
                        memset(nbuf, 0, i);
                        if (conf_access_type(ce->type) != OPEN_CONF) {
                            while (ul) {
                                if (ul->num != unum) {
                                    snprintf(newuid, sizeof(newuid), "%d\n", ul->num);
                                    strcat(nbuf, newuid);
                                }
                                ul = ul->next;
                            }
                        } else {
                            snprintf(newuid, sizeof(newuid), "%d\n", unum);
                            strcpy(nbuf, buf);
                            strcat(nbuf, newuid);
                        }
                        critical();
                        if (write_file(fd, nbuf) == -1)
                            return -1;
                        free(buf);
                        output("\n%s %s.\n\n", MSG_SUBRIGHTOK, user);
                    } else
                        output("\n%s\n\n", MSG_NORIG);
                    if (close_file(fd) == -1)
                        return -1;
                    free_userlist(saved);
                    non_critical();
                } else
                    output("\n%s\n\n", MSG_NOSUBSELF);
            } else
                output("\n%s\n\n", MSG_SUBCREATE);
        }
    } else
        output("\n%s\n\n", MSG_NONAME);
    return 0;
}

/*
 * cmd_read_text - read text in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_read_text(char *args)
{
    long textnum;

    textnum = parse_text(args);
    if (textnum) {
        if (!display_text(Last_conf, textnum, 0, 0))
            Last_text = textnum;
    }
    Rot13 = 0;
    return 0;
}

/*
 * cmd_whole_text - read text with absolute date
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_whole_text(char *args)
{
    long textnum;

    if (!args || (*args == '\0'))
        sprintf(args, "%ld", Last_text);
    textnum = parse_text(args);
    if (textnum) {
        Cont = 1;
        if (!display_text(Last_conf, textnum, 0, 1))
            Last_text = textnum;
        Cont = 0;
    }
    return 0;
}

/*
 * cmd_next_comment - read next comment in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_next_comment(char *args)
{
    long textnum;

    Last_conf = Current_conf;
    textnum = pop_comment();
    if (textnum == -1) {
        output("\n%s\n\n", MSG_NOMORECOM);
        return 0;
    }
    display_text(Current_conf, textnum, 1, 0);
    mark_as_read(textnum, Current_conf);
    push_read(Current_conf, textnum);
    Current_text = textnum;
    Last_text = textnum;
    return 0;
}

/*
 * cmd_next_text - read next text in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_next_text(char *args)
{
    long textnum;

    Last_conf = Current_conf;
    clear_comment();
    if (Nexttext != -1)
        textnum = Nexttext;
    else
        textnum = next_text(Current_conf);
    Nexttext = -1;
    if (textnum == 0) {
        output("\n%s\n\n", MSG_NOTEXTLEFT);
        return 0;
    }
    display_text(Current_conf, textnum, 1, 0);
    mark_as_read(textnum, Current_conf);
    push_read(Current_conf, textnum);
    Current_text = textnum;
    Last_text = textnum;
    return 0;
}

/*
 * cmd_next_conf - enter next conference with unread texts
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_next_conf(char *args)
{
    int conf;

    if (Nextconf != -1)
        conf = Nextconf;
    else
        conf = more_conf();
    Nextconf = -1;
    if (conf == -1) {
        output("\n%s\n\n", MSG_NOCONFLEFT);
        return 0;
    }
    set_conf(conf);
    cmd_where(args);
    clear_comment();
    Current_text = last_text(Current_conf, Uid);
    Last_text = Current_text;

    return 0;
}

/*
 * cmd_jump_over - skip rest of branch
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_jump_over(char *args)
{
    long textnum;
    int count;

    count = 0;
    clear_comment();
    textnum = Last_text;
    while (textnum > 0) {
        count += mark_as_read(textnum, Current_conf);
        stack_text(textnum);
        textnum = pop_comment();
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_JUMPONE);
    } else if (count == 0) {
        output("\n%s\n\n", MSG_JUMPNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_JUMPTEXT);
    }

    return 0;
}

/*
 * cmd_jump_tree - skip tree
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_jump_tree(char *args)
{
    long textnum;
    int count;

    if (!Current_conf) {
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }
    count = 0;
    if (!Last_text) {
        output("\n%s\n\n", MSG_READONE);
        return 0;
    }
    clear_comment();
    textnum = tree_top(Last_text);
    while (textnum > 0) {
        count += mark_as_read(textnum, Current_conf);
        stack_text(textnum);
        textnum = pop_comment();
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_JUMPONE);
    } else if (count == 0) {
        output("\n%s\n\n", MSG_JUMPNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_JUMPTEXT);
    }
    return 0;
}

/*
 * cmd_goto_text - skip all texts under argument
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_goto_text(char *args)
{
    LINE fname;
    long textnum;
    int count;

    Change_prompt = 1;
    if (!Current_conf) {
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }
    count = 0;
    clear_comment();
    textnum = parse_text(args);
    snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);
    if (file_exists(fname) != -1) {
        while (textnum > 0) {
            count += mark_as_unread(textnum, Current_conf);
            stack_text(textnum);
            textnum = pop_comment();
        }
    } else {
        if (textnum)
            output("\n%s\n\n", MSG_ERRTNUM);
        return 0;
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_URONE);
    } else if (count == 0) {
        output("\n%s\n\n", MSG_URNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_URTEXT);
    }
    return 0;
}

/*
 * cmd_unread_tree - unreads text tree
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_unread_tree(char *args)
{
    long textnum;
    int count;
    LINE fn;

    if (!Current_conf) {
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }
    if (args && *args)
        textnum = atol(args);
    else
        textnum = 0L;
    if (!textnum && Last_text)
        textnum = Last_text;
    if (!textnum) {
        output("\n%s\n\n", MSG_ERRTNUM);
        return 0;
    }
    snprintf(fn, sizeof(fn), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);
    if (file_exists(fn) == -1) {
        output("\n%s\n\n", MSG_ERRTNUM);
        return 0;
    }
    count = 0;
    Change_prompt = 1;
    clear_comment();
    textnum = tree_top(textnum);
    while (textnum > 0) {
        count += mark_as_unread(textnum, Current_conf);
        stack_text(textnum);
        textnum = pop_comment();
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_URONE);
    } else if (count == 0) {
        output("\n%s\n\n", MSG_URNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_URTEXT);
    }
    return 0;
}

/*
 * cmd_only - set unread texts in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_only(char *args)
{
    int fd;
    long textnum, last, first, age;
    struct CONFS_ENTRY cse, tcse;
    char *buf, *oldbuf, *nbuf, *ptr;
    LINE fname;

    Change_prompt = 1;
    if (args && *args) {
        ptr = fname;
        *ptr = 0;
        textnum = strtol(args, &ptr, 10);
        if (ptr == args) {
            textnum = -1;
        } else {
            if (*ptr == ' ') {
                while (*ptr == ' ')
                    ptr++;
                switch (*ptr) {
                case 'm':
                    age = textnum * 60;
                    break;
                case 't':
                    age = textnum * 3600;
                    break;
                case 'd':
                    age = textnum * 24 * 3600;
                    break;
                default:
                    age = -1;
                }
                if (age >= 0)
                    textnum = age_to_textno(age);
                else
                    textnum = -1;
            }
        }

        first = first_text(Current_conf, Uid);
        last = last_text(Current_conf, Uid);
        if (textnum > (last - first + 1))
            textnum = (last - first + 1);
        if (textnum >= 0) {
            strcpy(fname, Home);
            strcat(fname, CONFS_FILE);

            if ((fd = open_file(fname, 0)) == -1) {
                return -1;
            }
            if ((buf = read_file(fd)) == NULL) {
                return -1;
            }
            oldbuf = buf;

            while (buf) {
                buf = get_confs_entry(buf, &cse);
                free_confs_entry(&cse);
                if (cse.num == Current_conf)
                    break;
            }

            if (cse.num == Current_conf) {
                tcse.num = cse.num;
                if (textnum == last) {
                    tcse.il = NULL;
                } else {
                    tcse.il = (struct INT_LIST *) malloc
                        (sizeof(struct INT_LIST));
                    if (tcse.il) {
                        tcse.il->next = NULL;
                        tcse.il->from = 1;
                        tcse.il->to = last - textnum;
                    } else {
                        sys_error("cmd_only", 1, "malloc");
                        return -1;
                    }
                }
                buf = oldbuf;
                nbuf = replace_confs(&tcse, buf);
                free_confs_entry(&tcse);
                critical();
                if (write_file(fd, nbuf) == -1) {
                    return -1;
                }
            } else
                output("\n%s\n\n", MSG_CONFMISSING);

            if (close_file(fd) == -1) {
                return -1;
            }
            non_critical();
            clear_comment();
            cmd_where(args);
        } else
            output("\n%s\n\n", MSG_ERRNUMT);
    } else
        output("\n%s\n\n", MSG_ERRNUMT);
    return 0;
}

/*
 * cmd_mail - send a mail to user
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

/* New helper because we won't be sending sf7 in outgoing e-mail anymore (makes no sense 2026) PL 2026-05-26 */
static void
write_mail_utf8(FILE *pipe, const char *from_addr, const char *to_addr,
                const char *subject_sf7, const char *body_sf7)
{
    char *utf8_subject;
    char *utf8_body;

    utf8_subject = sf7_to_utf8_dup(subject_sf7);
    utf8_body = sf7_to_utf8_dup(body_sf7);

    if (!utf8_subject || !utf8_body) {
        free(utf8_subject);
        free(utf8_body);
        return;
    }

	fprintf(pipe, "%s%s\n", MSG_EMRETURN, from_addr);
    fprintf(pipe, "To: %s\n", to_addr);
    fprintf(pipe, "MIME-Version: 1.0\n");
    fprintf(pipe, "Content-Type: text/plain; charset=UTF-8\n");
    fprintf(pipe, "Content-Transfer-Encoding: 8bit\n");
    fprintf(pipe, "%s%s\n", MSG_EMSUB, utf8_subject);
    fprintf(pipe, "\n");
    fprintf(pipe, "%s", utf8_body);

    if (utf8_body[0] != '\0' && utf8_body[strlen(utf8_body) - 1] != '\n') {
        fprintf(pipe, "\n");
    }

    free(utf8_subject);
    free(utf8_body);
}

/*
 * make_ftn_mailcopy_recipient - format recipient for a local FTN netmail copy
 * args: FTN name, 4D/5D address, destination buffer and size
 *
 * Keep both the human-readable FTN name and the routable address in new
 * mailbox copies.  list_subj() can then show the name while the stored copy
 * remains self-describing.
 *
 * modified on 2026-08-10, PL
 */
static void
make_ftn_mailcopy_recipient(const char *name, const char *addr,
    char *out, size_t outsz)
{
    if (out == NULL || outsz == 0)
        return;

    out[0] = '\0';

    if (addr == NULL || *addr == '\0')
        return;

    if (name != NULL && *name != '\0' && strcmp(name, addr) != 0) {
        snprintf(out, outsz, "%s (%s)", name, addr);
    } else {
        strlcpy(out, addr, outsz);
    }
}

int
cmd_mail(char *args)
{
    LINE fname, tmpstr;
    LONG_LINE cmdline, tmp;
    LINE ftn_to_name, ftn_to_addr; /* modified on 2026-07-10, PL */
    char *username, *mailrec, *inbuf;
    int is_ftn_netmail; /* modified on 2026-07-10, PL */
    struct TEXT_HEADER th;
   	int conf, mailuid, uid, fd;
    FILE *pipe;
    struct passwd *pw;

    Change_prompt = 1;
    mailrec = NULL;
    is_ftn_netmail = 0; /* modified on 2026-07-10, PL */
    if (args && *args) {
        /* if (strchr(args, '@') || strchr(args, '!')) { */

        /* I remove the !-possbility now. That seems like some obsolete
         * news-thing which only causes potential security problems. OR
         * 00-01-02 */

        /*
         * FTN netmail also uses '@', but the address part is zone:net/node,
         * so it must be detected before the ordinary Internet mail branch.
         *
         * modified on 2026-07-10, PL
         */
        if (parse_ftn_netmail_recipient(args, ftn_to_name,
                sizeof(ftn_to_name), ftn_to_addr,
                sizeof(ftn_to_addr)) == 0) {

        /*  
         * A legacy 4D address is fine as long as its zone identifies exactly
         * one configured NETMAIL area.  Otherwise require an explicit FTN
         * domain so the job does not fail later in ftntoss.
         *
         * modified on 2026-08-07, PL
         */
        if (strchr(ftn_to_addr, '@') == NULL &&
            ftn_netmail_address_needs_domain(ftn_to_addr)) {
            output("\n%s\n\n", MSG_FTN_AMBIGUOUS);
            return 0;
         }

        if (!ENABLE_FTN_POSTING) {
            output("\n%s\n\n", MSG_NONETMAIL);
            return 0;
        }

        mailrec = ftn_to_name;
        mailuid = 0;
        is_ftn_netmail = 1;
        
    } else if (strchr(args, '@')) {


        if (!ENABLE_EMAIL) {
            output("\n%s\n\n", MSG_OUTBOUND_EMAIL_OFF);
            return 0;
        }
        
        strcpy(tmp, args);

            /* Only allow a minimum of nonalphanum chars in mail address */
            if (strip_string(tmp, "@+.-_%") != 0 || tmp[0] == '-') {
                output("\n%s\n\n", MSG_BADAD);
                return 0;
            }

            mailrec = args;
            mailuid = 0;

        } else {
            username = expand_name(args, USER, 0, NULL);
            if (!username) {
                return 0;
            }
            mailuid = user_uid(username);
            conf = mailuid - (mailuid * 2);
        }
        th.num = 0L;
        th.author = Uid;
        th.comment_num = 0;
        th.comment_conf = 0;
        th.comment_author = 0;
        th.time = 0;
        th.size = 0;
        th.type = TYPE_TEXT;
        strcpy(th.subject, "");
        strcpy(fname, Home);
        strcat(fname, EDIT_FILE);
        if (mailuid) {
            disp_note(mailuid);
            uid = mailuid - (mailuid * 2);
        } else {
            output("\n");
            uid = 0;
        }
        display_header(&th, 1, uid, 0, mailrec);
        if (strlen(th.subject) == 0) {
            output("\n");
            return 0;
        }
        if (line_ed(fname, &th, uid, 1, 0, NULL, mailrec) == NULL) {        /* Article deleted */
            output("\n%s\n\n", MSG_TEXTREM);
            return 0;
        }
        if (mailuid) {
            if (save_text(fname, &th, conf) == -1) {
                output("\n%s\n\n", MSG_CONFMISSING);          /* Panic, conference missing, shouldn't happen */
                return -1;
            }
            output("%s\n\n", MSG_SAVED);
        } else if (is_ftn_netmail) {
            if ((fd = open_file(fname, 0)) == -1) {
                return -1;
            }
            if ((inbuf = read_file(fd)) == NULL) {
                return -1;
            }
            if (close_file(fd) == -1) {
                return -1;
            }

            if (queue_ftn_netmail(Uid, ftn_to_name, ftn_to_addr,
                    th.subject, inbuf) != 0) {
                free(inbuf);
                output("%s\n\n", MSG_NONETMAIL);
                return -1;
            }

            if (Copy) {
                /*
                 * Keep local copy in SklaffKOM's internal SF7 form.
                 */
                make_ftn_mailcopy_recipient(ftn_to_name, ftn_to_addr,
                    tmpstr, sizeof(tmpstr));
                (void) save_mailcopy(tmpstr, th.subject, inbuf);
            }

            free(inbuf);
            unlink(fname);
            output("%s\n\n", MSG_NETMAILED);
        } else {
            snprintf(cmdline, sizeof(cmdline), "%s %s", SENDMAIL_BIN, mailrec);
            if ((pipe = (FILE *) popen(cmdline, "w")) == NULL) {
                output("%s\n\n", MSG_NOMAIL);                     /* Cannot exec mailprgm / sendmail. */
                return -1;
            }
            if ((fd = open_file(fname, 0)) == -1) {
                return -1;
            }
            if ((inbuf = read_file(fd)) == NULL) {
                return -1;
            }
            if (close_file(fd) == -1) {
                return -1;
            }
			pw = getpwuid(Uid);
			snprintf(tmpstr, sizeof(tmpstr), "<%s@%s>", pw->pw_name, MACHINE_NAME);

			write_mail_utf8(pipe, tmpstr, mailrec, th.subject, inbuf);

			pclose(pipe);

			if (Copy) {
    			/*
     			* Keep local copy in SklaffKOM's internal SF7 form.
     			*/
    		(void) save_mailcopy(mailrec, th.subject, inbuf);
			}

			free(inbuf);
            unlink(fname);
            output("%s\n\n", MSG_MAILED);
        }
    } else
        output("\n%s\n\n", MSG_NORECIP);
    Last_text = 0;
    return 0;
}

static int text_body_header_value(struct TEXT_BODY *, const char *, char *,
    size_t); /* modified on 2026-07-13, PL */
static void netmail_reply_name_from_fromline(const char *, const char *, char *,
    size_t); /* modified on 2026-07-13, PL */
static void ftn_addr_from_msgid(const char *, char *, size_t); /* modified on 2026-07-13, PL */
static void ftn_addr_from_fromline(const char *, char *, size_t); /* modified on 2026-07-13, PL */

/*
 * cmd_personal - make a personal comment to a text
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_personal(char *args)
{
    LINE fname, mr, cmdline, tmpstr;
    LINE ftn_to_name, ftn_to_addr;
    LONG_LINE tmp, ftn_reply_msgid, ftn_fromline;
    char *buf, *oldbuf, *mailrec, *ptr2, *ptr3, *inbuf, *ptr4;
    char sav;
    int conf, fd, commentuid, uid, is_ftn_personal, is_ftn_conf;
    long textnum, last, commenttext;
    struct TEXT_HEADER th, *thtmp;
    struct TEXT_BODY *tb;
    struct TEXT_ENTRY te;
    struct CONF_ENTRY *ce;
    struct passwd *pw;
    FILE *pipe;

    Change_prompt = 1;
    if (!Current_conf) {
        output("\n%s\n\n", MSG_NOPERMBOX);
        return 0;
    }
    if (!args || (*args == '\0')) {
        if (Last_conf == Current_conf)
            textnum = Last_text;
        else {
            output("\n%s\n\n", MSG_NOTINCONF);
            return 0;
        }
    } else {
        textnum = parse_text(args);
    }

    last = last_text(Current_conf, Uid);

    if ((textnum <= 0) || (textnum > last)) {
        if (textnum)
            output("\n%s\n\n", MSG_ERRTNUM);
        else
            output("\n%s\n\n", MSG_NOLASTTEXT);
        return 0;
    }
    snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);

    if ((fd = open_file(fname, OPEN_QUIET)) == -1) {
        output("\n%s\n\n", MSG_NOTEXT);
        return 0;
    }
    if ((buf = read_file(fd)) == NULL) {
        output("\n%s\n\n", MSG_NOREAD);
        return 0;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        return 0;
    }
    buf = get_text_entry(buf, &te);

    free(oldbuf);

    thtmp = &te.th;
    commenttext = thtmp->num;
    commentuid = thtmp->author;
    mailrec = NULL;
    is_ftn_personal = 0;
    is_ftn_conf = 0;
    ftn_to_name[0] = '\0';
    ftn_to_addr[0] = '\0';
    ftn_reply_msgid[0] = '\0';
    ftn_fromline[0] = '\0';

    ce = get_conf_struct(Current_conf);
    if (ce != NULL && conf_is_ftn(ce->type))
        is_ftn_conf = 1;

    if (is_ftn_conf) {
        /*
         * Personal comment to an imported FTN conference text.  Imported FTN
         * texts may not always look like local user texts in the header, so
         * detect the external sender from the FTN metadata in the body instead
         * of relying only on th.author.
         *
         * modified on 2026-07-13, PL
         */
        if (text_body_header_value(te.body, "FTN-FromAddr:",
                ftn_to_addr, sizeof(ftn_to_addr)) != 0)
            text_body_header_value(te.body, "FTN-FROMADDR:",
                ftn_to_addr, sizeof(ftn_to_addr));

        if (text_body_header_value(te.body, "FTN-MSGID:",
                ftn_reply_msgid, sizeof(ftn_reply_msgid)) != 0) {
            if (text_body_header_value(te.body, "MSGID:",
                    ftn_reply_msgid, sizeof(ftn_reply_msgid)) != 0)
                text_body_header_value(te.body, "\001MSGID:",
                    ftn_reply_msgid, sizeof(ftn_reply_msgid));
        }

        text_body_header_value(te.body, "From:",
            ftn_fromline, sizeof(ftn_fromline));

        if (ftn_to_addr[0] == '\0')
            ftn_addr_from_msgid(ftn_reply_msgid, ftn_to_addr,
                sizeof(ftn_to_addr));

        if (ftn_to_addr[0] == '\0')
            ftn_addr_from_fromline(ftn_fromline, ftn_to_addr,
                sizeof(ftn_to_addr));

        dlog(7, "cmd_personal: FTN personal probe author=%d from=[%s] addr=[%s] msgid=[%s]",
            commentuid, ftn_fromline[0] ? ftn_fromline : "(none)",
            ftn_to_addr[0] ? ftn_to_addr : "(none)",
            ftn_reply_msgid[0] ? ftn_reply_msgid : "(none)");

        if (ftn_to_addr[0] != '\0') {
            netmail_reply_name_from_fromline(ftn_fromline, ftn_to_addr,
                ftn_to_name, sizeof(ftn_to_name));

            if (ftn_to_name[0] == '\0')
                strlcpy(ftn_to_name, ftn_to_addr, sizeof(ftn_to_name));

            mailrec = ftn_to_name;
            is_ftn_personal = 1;

            /*
             * Force the rest of cmd_personal down the external-recipient path.
             * Otherwise a non-zero imported author value can make this look
             * like an ordinary local/FTN conference comment.
             *
             * modified on 2026-07-13, PL
             */
            commentuid = 0;

            dlog(6, "cmd_personal: FTN personal reply to=[%s] addr=[%s] reply=[%s]",
                ftn_to_name, ftn_to_addr, ftn_reply_msgid);
        } else if (!commentuid) {
            output("\n%s\n\n", MSG_BADAD);
            free_text_entry(&te);
            return 0;
        }
    }

    if (is_ftn_personal && !ENABLE_FTN_POSTING) {
        output("\n%s\n\n", MSG_NONETMAIL);
        free_text_entry(&te);
        return 0;
    }

    if (!commentuid && !is_ftn_personal) {
    
    if (!ENABLE_EMAIL) {
        output("\n%s\n\n", MSG_OUTBOUND_EMAIL_OFF);
        free_text_entry(&te);
        return 0;
    }
    
        tb = te.body;
        while (tb) {
            if ((ptr2 = strstr(tb->line, MSG_EMFROM)) != NULL)
                break;
            else if ((ptr2 = strstr(tb->line, MSG_EMFROM2)) != NULL)
                break;
            else if ((ptr2 = strstr(tb->line, MSG_EMFROM3)) != NULL)
                break;
            tb = tb->next;
        }
        ptr2 = ptr2 + strlen(MSG_EMFROM);
        ptr3 = strchr(ptr2, '@');
        if (!ptr3)
            ptr3 = strchr(ptr2, '!');
        if (ptr3) {
            while ((*ptr3 != ' ') && (*ptr3 != '<'))
                ptr3--;
            ptr3++;
            ptr4 = strchr(ptr3, '>');
            if (!ptr4)
                ptr4 = strchr(ptr3, ' ');
            if (ptr4) {
                sav = *ptr4;
                *ptr4 = '\0';
            }
            strcpy(mr, ptr3);
            if (ptr4)
                *ptr4 = sav;
        } else {
            ptr3 = strchr(ptr2, '(');
            if (!ptr3)
                ptr3 = strchr(ptr2, '<');
            if (ptr3) {
                ptr3--;
                sav = *ptr3;
                *ptr3 = '\0';
                strcpy(mr, ptr2);
                *ptr3 = sav;
            } else
                strcpy(mr, ptr2);
        }
        strcpy(tmp, mr);
        /* Only allow a minimum of nonalphanum chars in mail address */
        if (strip_string(tmp, "@+.-_%") != 0 || tmp[0] == '-') {
            output("\n%s\n\n", MSG_BADAD);
            free_text_entry(&te);
            return 0;
        }
        mailrec = mr;
    }
    strlcpy(th.subject, thtmp->subject, sizeof(th.subject));
    free_text_entry(&te);

    conf = commentuid - (commentuid * 2);
    th.num = 0L;
    th.author = Uid;
    th.comment_num = commenttext;
    th.comment_conf = Current_conf;
    th.comment_author = commentuid;
    th.time = 0;
    th.size = 0;
    th.type = TYPE_TEXT;
    strcpy(fname, Home);
    strcat(fname, EDIT_FILE);
    if (!commentuid) {
        output("\n");
    } else {
        disp_note(commentuid);
    }
    uid = commentuid - (commentuid * 2);
    display_header(&th, Subject_change, uid, 0, mailrec);
    if (line_ed(fname, &th, uid, 1, 0, NULL, mailrec) == NULL) {
        output("\n%s\n\n", MSG_TEXTREM);
        return 0;
    }
    if (is_ftn_personal) {
        if ((fd = open_file(fname, 0)) == -1) {
            return -1;
        }
        if ((inbuf = read_file(fd)) == NULL) {
            return -1;
        }
        if (close_file(fd) == -1) {
            return -1;
        }

        if (queue_ftn_netmail_reply(Uid, ftn_to_name, ftn_to_addr,
                th.subject, inbuf, ftn_reply_msgid) != 0) {
            free(inbuf);
            output("%s\n\n", MSG_NONETMAIL);
            return -1;
        }

        if (Copy) {
            /*
             * Keep local copy in SklaffKOM's internal SF7 form.
             *
             * modified on 2026-07-13, PL
             */
            make_ftn_mailcopy_recipient(ftn_to_name, ftn_to_addr,
                tmpstr, sizeof(tmpstr));
            (void) save_mailcopy(tmpstr, th.subject, inbuf);
        }

        free(inbuf);
        unlink(fname);
        output("%s\n\n", MSG_MAILED);
        return 0;
    } else if (commentuid || (th.author && conf)) {
        if (save_text(fname, &th, conf) == -1) {
            output("\n%s\n\n", MSG_CONFMISSING);
            return -1;
        }
    } else {
        snprintf(cmdline, sizeof(cmdline), "%s %s", SENDMAIL_BIN, mailrec);
        if ((pipe = (FILE *) popen(cmdline, "w")) == NULL) {
            output("%s\n\n", MSG_NOMAIL);
            return -1;
        }
        if ((fd = open_file(fname, 0)) == -1) {
            return -1;
        }
        if ((inbuf = read_file(fd)) == NULL) {
            return -1;
        }
        if (close_file(fd) == -1) {
            return -1;
        }
       	pw = getpwuid(Uid);
	   	snprintf(tmpstr, sizeof(tmpstr), "<%s@%s>", pw->pw_name, MACHINE_NAME);

		write_mail_utf8(pipe, tmpstr, mailrec, th.subject, inbuf);

	   	pclose(pipe);

	   	if (Copy) {
          	/*
     		* Keep local copy in SklaffKOM's internal SF7 form.
     		*/
       		(void) save_mailcopy(mailrec, th.subject, inbuf);
       	}

       	free(inbuf);
        unlink(fname);
        output("%s\n\n", MSG_MAILED);
        return 0;
    }
    output("%s\n\n", MSG_SAVED);
    Last_text = 0;
    return 0;
}

/*
 * show_post_warning - display an optional external posting warning
 * args: warning file path and symbolic name
 */

static void
show_post_warning(const char *path, const char *name)
{
    char *buf;
    int fd;

    if ((fd = open_file(path, OPEN_QUIET)) == -1) {
        dlog(6, "show_post_warning: optional %s not available: %s",
            name, path);
        return;
    }

    if ((buf = read_file(fd)) == NULL) {
        dlog(3, "show_post_warning: read_file %s failed", name);
        (void) close_file(fd);
        return;
    }

    if (close_file(fd) == -1) {
        dlog(3, "show_post_warning: close_file %s failed", name);
        free(buf);
        return;
    }

    dlog(8, "show_post_warning: %s shown, bytes=%zu",
        name, strlen(buf));

    output("%s", buf);
    free(buf);
    output("\n");
}

/*
 * cmd_post_text - post text in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_post_text(char *args)
{
    LINE fname, cname;
    char *confname, *un, *inbuf;
    struct TEXT_HEADER th;
    int confid, fd;
    long textnum;
    struct CONF_ENTRY *ce;
    LONG_LINE uname, cmdline; /* We don't use group anymore */
    LONG_LINE tmp;            /* moved here for inews header generation (2025-08-07, PL) */
    FILE *pipe;
    struct SKLAFFRC *rc;
	/* Lot's of logging added November 2025 PL */
    dlog(6, "cmd_post_text: enter args=[%s]", (args && *args) ? args : "(empty)");
    Change_prompt = 1;
    un = NULL;
    if (!args || (*args == '\0')) {
        strcpy(args, conf_name(Current_conf, cname));
        confid = Current_conf;
        dlog(7, "cmd_post_text: no args -> default conf id=%d name=[%s]", confid, cname);
    } else {
        confname = expand_name(args, CONF, 0, NULL);
        if (!confname) {
            dlog(4, "cmd_post_text: expand_name failed for args=[%s]", args);
            return 0;
        }
        confid = conf_num(confname);
        dlog(7, "cmd_post_text: expanded conf args=[%s] -> id=%d", args, confid);
    }

    if (!confid) {
        dlog(3, "cmd_post_text: invalid confid (0) -> MSG_NOPOSTMBOX");
        output("\n%s\n\n", MSG_NOPOSTMBOX);
        return 0;
    }
    if (!member_of(Uid, confid)) {
        dlog(4, "cmd_post_text: user %d not member of conf %d -> MSG_NOSUB", Uid, confid);
        output("\n%s\n\n", MSG_NOSUB);
        return 0;
    }
    th.author = Uid;
    ce = get_conf_struct(confid);
    
    if (conf_is_news(ce->type) && !ENABLE_USENET_POSTING) {
        dlog(5, "cmd_post_text: Usenet posting disabled");
        output("\n%s\n\n", MSG_USENET_POSTING_OFF);
        return 0;
    }
    if (conf_is_ftn(ce->type) && !ENABLE_FTN_POSTING) {
        dlog(5, "cmd_post_text: FTN posting disabled");
        output("\n%s\n\n", MSG_NOFTN);
        return 0;
    }
    
#ifndef POSTING_OK
    /* News and FTN posting use their independent configure flags. */
    if (conf_is_external(ce->type) && !conf_is_news(ce->type) &&
        !conf_is_ftn(ce->type)) {
        dlog(5, "cmd_post_text: external conf but POSTING_OK not defined -> MSG_NONEWS");
        output("\n%s\n\n", MSG_NONEWS);
        return 0;
    }
#endif
    /* Usenet posting is now selected by configure, not legacy POSTING_OK. */
    if (conf_is_news(ce->type)) {
        struct passwd *pw = getpwuid(Uid);
        snprintf(uname, sizeof(uname), "%s <%s@%s>",
    		user_name(Uid, tmp), pw->pw_name, MACHINE_NAME);
        un = uname;
 //     snprintf(group, sizeof(group), "%s %s", MSG_NGROUP, conf_name(confid, tmp));
        th.author = 0;
        dlog(6, "cmd_post_text: NEWS posting mode, uname=[%s]", uname);
    }
    th.num = 0L;
    th.comment_num = 0;
    th.comment_conf = 0;
    th.comment_author = 0;
    th.size = 0;
    th.time = 0;
    strcpy(th.subject, "");
    th.type = TYPE_TEXT;
    strcpy(fname, Home);
    strcat(fname, EDIT_FILE);
    dlog(7, "cmd_post_text: edit file path=[%s]", fname);
    output("\n");
    if (conf_is_news(ce->type))
        show_post_warning(POST_INFO, "POST_INFO");
    else if (conf_is_ftn(ce->type))
        show_post_warning(POST_FTNINFO, "POST_FTNINFO");
    display_header(&th, 1, confid, 0, un);
    dlog(7, "cmd_post_text: header done, subject=[%s]", th.subject);

    if (strlen(th.subject) == 0) {
        dlog(6, "cmd_post_text: empty subject -> cancel");
        output("\n");
        return 0;
    }
    if (line_ed(fname, &th, confid, 1, 1, NULL, un) == NULL) {
        dlog(5, "cmd_post_text: editor returned NULL -> MSG_TEXTREM");
        output("\n%s\n\n", MSG_TEXTREM);
        return 0;
    }
    if (un) {
        /* Build inews command line; capture stderr if LOGLEVEL >= 8 */
#if defined(LOGLEVEL) && (LOGLEVEL >= 8)
        if (INEWS_ARGS[0]) {
            snprintf(cmdline, sizeof(cmdline),
                     "%s %s 2>/tmp/inews.err.%d",
                     INEWS_BIN, INEWS_ARGS, getpid());
        } else {
            snprintf(cmdline, sizeof(cmdline),
                     "%s 2>/tmp/inews.err.%d",
                     INEWS_BIN, getpid());
        }
#else
        if (INEWS_ARGS[0]) {
            snprintf(cmdline, sizeof(cmdline), "%s %s",
                     INEWS_BIN, INEWS_ARGS);
        } else {
            snprintf(cmdline, sizeof(cmdline), "%s", INEWS_BIN);
        }
#endif
        dlog(6, "cmd_post_text: inews INEWS_BIN=[%s]", INEWS_BIN);
        dlog(6, "cmd_post_text: inews INEWS_ARGS=[%s]", INEWS_ARGS);
        dlog(6, "cmd_post_text: inews cmdline=[%s]", cmdline);
        dlog(7, "cmd_post_text: env SERVER=[%s] NNTPSERVER=[%s] PATH=[%s]",
             getenv("SERVER") ? getenv("SERVER") : "(unset)",
             getenv("NNTPSERVER") ? getenv("NNTPSERVER") : "(unset)",
             getenv("PATH") ? getenv("PATH") : "(unset)");

        if ((pipe = (FILE *) popen(cmdline, "w")) == NULL) {
            dlog(2, "cmd_post_text: popen inews failed");
            output("%s\n\n", MSG_NOINEWS);
            return -1;
        }

        if ((fd = open_file(fname, 0)) == -1) {
            dlog(2, "cmd_post_text: open_file edit file failed: %s", fname);
            return -1;
        }
        if ((inbuf = read_file(fd)) == NULL) {
            dlog(2, "cmd_post_text: read_file edit file failed: %s", fname);
            return -1;
        }
        if (close_file(fd) == -1) {
            dlog(3, "cmd_post_text: close_file edit file failed: %s", fname);
            return -1;
        }
        rc = read_sklaffrc(Uid);
        char *utf8_body = NULL;
		char *utf8_subject = NULL;
		char *utf8_uname = NULL;
		char *utf8_sig = NULL;

		utf8_body = sf7_to_utf8_dup(inbuf);
		utf8_subject = sf7_to_utf8_dup(th.subject);
		utf8_uname = sf7_to_utf8_dup(uname);

		if (rc && rc->sig[0])
    		utf8_sig = sf7_to_utf8_dup(rc->sig);

		if (!utf8_body || !utf8_subject || !utf8_uname || ((rc && rc->sig[0]) && !utf8_sig)) {
    		dlog(2, "cmd_post_text: sf7_to_utf8_dup failed");
    		free(utf8_body);
    		free(utf8_subject);
    		free(utf8_uname);
    		free(utf8_sig);
    	if (rc != NULL ){
        	free(rc);
        }
    		free(inbuf);
    		pclose(pipe);
    		return -1;
		}


		dlog(7, "cmd_post_text: post headers From=[%s] Group=[%s] Subject=[%s]",
             uname, conf_name(confid, tmp), th.subject);
        dlog(8, "cmd_post_text: body bytes=%zu sig=%s",
             strlen(inbuf), (rc && rc->sig[0]) ? "yes" : "no");

#if defined(LOGLEVEL) && (LOGLEVEL >= 9)
        /* Optional: dump full article to /tmp for deep debugging */
        {
            char dbgfile[256];
            FILE *dbg;
            snprintf(dbgfile, sizeof(dbgfile), "/tmp/sklaffkom-inews-%d.txt", getpid());
            dbg = fopen(dbgfile, "w");
            if (dbg) {
				fprintf(dbg, "From: %s\n", utf8_uname);
                fprintf(dbg, "Newsgroups: %s\n", conf_name(confid, tmp));
                fprintf(dbg, "Subject: %s\n", utf8_subject);
                fprintf(dbg, "Content-Type: text/plain; charset=UTF-8\n");
                fprintf(dbg, "MIME-Version: 1.0\n\n");
                fputs(utf8_body, dbg);
                if (utf8_sig && utf8_sig[0]) {
    				fputs("\n-- \n", dbg);
    				fputs(utf8_sig, dbg);
    				fputc('\n', dbg);
				}
                fclose(dbg);
                dlog(9, "cmd_post_text: article dump saved: %s", dbgfile);
            } else {
                dlog(8, "cmd_post_text: article dump fopen failed");
            }
        }
#endif /* LOGLEVEL >= 9 */

        /* Emit article to inews */
        /* We experiment with utf8 now */
		fprintf(pipe, "From: %s\n", utf8_uname);
		fprintf(pipe, "Newsgroups: %s\n", conf_name(confid, tmp));
		fprintf(pipe, "Subject: %s\n", utf8_subject);
		fprintf(pipe, "Content-Type: text/plain; charset=UTF-8\n");
		fprintf(pipe, "MIME-Version: 1.0\n");
		fprintf(pipe, "\n");
		fprintf(pipe, "%s\n", utf8_body);
		if (utf8_sig && utf8_sig[0]) {
    		fprintf(pipe, "-- \n%s\n", utf8_sig);
		}



/*		fprintf(pipe, "From: %s\n", uname);
        fprintf(pipe, "Newsgroups: %s\n", conf_name(confid, tmp));
        fprintf(pipe, "Subject: %s\n", th.subject);
        fprintf(pipe, "Content-Type: text/plain; charset=UTF-8\n");
        fprintf(pipe, "MIME-Version: 1.0\n");
        fprintf(pipe, "\n");
        fprintf(pipe, "%s\n", inbuf);
        if (rc && rc->sig[0]) {
            fprintf(pipe, "-- \n%s\n", rc->sig);
        }
*/
        if (fflush(pipe) != 0) {
            dlog(3, "cmd_post_text: fflush(pipe) failed before pclose");
        } else {
            dlog(7, "cmd_post_text: fflush(pipe) OK");
        }
		/*
        dlog(7, "cmd_post_text: sending EOT (^D) to inews");
        fputs("\004", pipe);  
		*/
        free(utf8_uname);
		free(utf8_subject);
		free(utf8_body);
		free(utf8_sig);

		if (rc != NULL) {
            free(rc);
        }
        free(inbuf);

        {
            int pstat = pclose(pipe);
            dlog(6, "cmd_post_text: inews pclose status=%d", pstat);
#ifdef WIFEXITED
            if (WIFEXITED(pstat)) dlog(7, "cmd_post_text: inews exit=%d", WEXITSTATUS(pstat));
            if (WIFSIGNALED(pstat)) dlog(3, "cmd_post_text: inews signaled sig=%d", WTERMSIG(pstat));
#endif
#if defined(LOGLEVEL) && (LOGLEVEL >= 8)
            {
                char errpath[64];
                snprintf(errpath, sizeof(errpath), "/tmp/inews.err.%d", getpid());
                dlog(8, "cmd_post_text: inews stderr (if any): %s", errpath);
            }
#endif
        }

        dlog(6, "cmd_post_text: unlink temp file %s", fname);
        unlink(fname);
        output("%s\n\n", MSG_POSTED);
        dlog(6, "cmd_post_text: leave (posted via inews)");
        return 0;
    } else if ((textnum = save_text(fname, &th, confid)) == -1) {
        dlog(3, "cmd_post_text: save_text failed -> MSG_CONFMISSING");
        output("\n%s\n\n", MSG_CONFMISSING);
        return -1;
    }
    output("%s %ld %s\n\n", MSG_TEXTNAME, textnum, MSG_SAVED2);
    if (confid != Current_conf) {
        Last_text = 0;
    } else {
        Last_text = textnum;
    }
    mark_as_read(textnum, confid);
    export_ftn_post_if_needed(ce, textnum); /* modified on 2026-06-14, PL */
	dlog(6, "cmd_post_text: leave (saved local text %ld in conf %d)", textnum, confid);
    return 0;
}

static int
text_body_header_value(struct TEXT_BODY *tb, const char *key,
    char *out, size_t outsz)
{
    size_t keylen;
    char *v;

    if (key == NULL || out == NULL || outsz == 0)
        return -1;

    out[0] = '\0';
    keylen = strlen(key);

    while (tb != NULL) {
        if (strncmp(tb->line, key, keylen) == 0) {
            v = tb->line + keylen;

            while (*v == ' ' || *v == '\t')
                v++;

            strlcpy(out, v, outsz);
            out[strcspn(out, "\r\n")] = '\0';

            while (strlen(out) > 0 &&
                (out[strlen(out) - 1] == ' ' ||
                 out[strlen(out) - 1] == '\t'))
                out[strlen(out) - 1] = '\0';

            return 0;
        }

        tb = tb->next;
    }

    return -1;
}

static void
netmail_reply_name_from_fromline(const char *fromline, const char *addr,
    char *out, size_t outsz)
{
    char *p;
    char *q;

    if (out == NULL || outsz == 0)
        return;

    out[0] = '\0';

    if (fromline == NULL || *fromline == '\0')
        return;

    strlcpy(out, fromline, outsz);

    /*
     * Imported netmail is stored as "Name (zone:net/node)".  For a reply,
     * the FTN recipient name should be only the name part.
     *
     * modified on 2026-07-13, PL
     */
    if (addr != NULL && *addr != '\0') {
        p = strstr(out, addr);
        if (p != NULL) {
            q = p;

            while (q > out && (q[-1] == ' ' || q[-1] == '('))
                q--;

            *q = '\0';
        }
    }

    while (strlen(out) > 0 &&
        (out[strlen(out) - 1] == ' ' ||
         out[strlen(out) - 1] == '\t'))
        out[strlen(out) - 1] = '\0';
}


static void
ftn_addr_from_msgid(const char *msgid, char *out, size_t outsz)
{
    const char *p;
    size_t len;

    if (out == NULL || outsz == 0)
        return;

    out[0] = '\0';

    if (msgid == NULL)
        return;

    p = msgid;
    while (*p == ' ' || *p == '\t')
        p++;

    len = 0;
    while (p[len] != '\0' && p[len] != ' ' && p[len] != '\t' &&
        p[len] != '\r' && p[len] != '\n')
        len++;

    if (len == 0 || len >= outsz)
        return;

    memcpy(out, p, len);
    out[len] = '\0';

    if (strchr(out, ':') == NULL || strchr(out, '/') == NULL)
        out[0] = '\0';
}

static void
ftn_addr_from_fromline(const char *fromline, char *out, size_t outsz)
{
    const char *p, *end;
    size_t len;

    if (out == NULL || outsz == 0)
        return;

    out[0] = '\0';

    if (fromline == NULL)
        return;

    /*
     * FTN conference imports usually show external senders as
     * "Name (zone:net/node[.point])".  Personal replies need the FTN
     * address, so fall back to extracting the address from that From line
     * if no explicit FTN-FromAddr header was stored.
     *
     * modified on 2026-07-13, PL
     */
    p = strchr(fromline, '(');
    while (p != NULL) {
        p++;
        end = strchr(p, ')');
        if (end == NULL)
            break;

        len = (size_t)(end - p);
        if (len > 0 && len < outsz) {
            memcpy(out, p, len);
            out[len] = '\0';

            if (strchr(out, ':') != NULL && strchr(out, '/') != NULL)
                return;

            out[0] = '\0';
        }

        p = strchr(end + 1, '(');
    }
}

/*
 * cmd_comment - post a comment to a text/mail
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_comment(char *args)
{
    LINE fname, newline, mr, cmdline, uname, refname, reference, tmpstr;
    LINE ftn_to_name, ftn_to_addr;
    LONG_LINE group, tmp, cname;
    LONG_LINE ftn_reply_msgid, ftn_fromline;
    char *buf, *oldbuf, *nbuf, *ptr2, *mailrec, *inbuf, *ptr3, *ptr4, sav;
    int conf, fd, commentuid, allow, nc, *ptr, i, right;
	int is_ftn_reply; /* 2026-06-20 PL */
    int is_netmail_reply; /* modified on 2026-07-13, PL */
    long textnum, last, commenttext, savednum;
    struct TEXT_HEADER th, *thtmp;
    struct TEXT_BODY *tb;
    struct TEXT_ENTRY te;
    struct CONF_ENTRY *ce, *ce2;
    struct passwd *pw;
    struct SKLAFFRC *rc;
    struct USER_LIST *ul;
    FILE *pipe;

    dlog(6, "cmd_comment: enter args=[%s]", (args && *args) ? args : "(empty)");

    Change_prompt = 1;
    if (!args || (*args == '\0')) {
        if (Last_conf == Current_conf)
            textnum = Last_text;
        else {
            dlog(4, "cmd_comment: not in current conf -> MSG_NOTINCONF");
            output("\n%s\n\n", MSG_NOTINCONF);
            return 0;
        }
    } else {
        textnum = parse_text(args);
    }

    last = last_text(Current_conf, Uid);
    if ((textnum <= 0) || (textnum > last)) {
        if (textnum)
            output("\n%s\n\n", MSG_ERRTNUM);
        dlog(5, "cmd_comment: invalid textnum=%ld (last=%ld)", textnum, last);
        return 0;
    }
    if (Current_conf > 0) {
        snprintf(cname, sizeof(cname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);
        allow = 1;
        dlog(7, "cmd_comment: loading text from DB path=[%s] allow=%d", cname, allow);
    } else {
        snprintf(cname, sizeof(cname), "%s/%ld", Mbox, textnum);
        allow = 0;
        dlog(7, "cmd_comment: loading text from MBOX path=[%s] allow=%d", cname, allow);
    }

    if ((fd = open_file(cname, OPEN_QUIET)) == -1) {
        dlog(3, "cmd_comment: open_file failed: %s", cname);
        output("\n%s\n\n", MSG_NOTEXT);
        return 0;
    }
    if ((buf = read_file(fd)) == NULL) {
        dlog(3, "cmd_comment: read_file failed: %s", cname);
        output("\n%s\n\n", MSG_NOREAD);
        return 0;
    }
    if (close_file(fd) == -1) {
        dlog(3, "cmd_comment: close_file failed: %s", cname);
        return 0;
    }
    oldbuf = buf;
    buf = get_text_entry(buf, &te);

    free(oldbuf);

    thtmp = &te.th;
    commenttext = thtmp->num;
    commentuid = thtmp->author;
    is_ftn_reply = 0;

    if (Current_conf > 0) {
        ce = get_conf_struct(Current_conf);
        if (ce != NULL) {
            is_ftn_reply = conf_is_ftn(ce->type);
        }
    }
    dlog(6, "cmd_comment: replying to text=%ld author=%d subject=[%s]",
         commenttext, commentuid, thtmp->subject);

    mailrec = NULL;
    is_netmail_reply = 0;
    ftn_to_name[0] = '\0';
    ftn_to_addr[0] = '\0';
    ftn_reply_msgid[0] = '\0';
    ftn_fromline[0] = '\0';

    /*
     * Imported FTN netmail lives in the private mailbox with author 0,
     * just like imported Internet mail.  Detect it before the ordinary
     * mail-reply parser, since FTN addresses are not Internet addresses.
     *
     * modified on 2026-07-13, PL
     */
    if (!Current_conf && !commentuid) {
        text_body_header_value(te.body, "FTN-FromAddr:",
            ftn_to_addr, sizeof(ftn_to_addr));
        text_body_header_value(te.body, "FTN-MSGID:",
            ftn_reply_msgid, sizeof(ftn_reply_msgid));
        text_body_header_value(te.body, "From:",
            ftn_fromline, sizeof(ftn_fromline));

        if (ftn_to_addr[0] != '\0') {
            netmail_reply_name_from_fromline(ftn_fromline, ftn_to_addr,
                ftn_to_name, sizeof(ftn_to_name));

            if (ftn_to_name[0] == '\0')
                strlcpy(ftn_to_name, ftn_to_addr, sizeof(ftn_to_name));

            mailrec = ftn_to_name;
            is_netmail_reply = 1;

            dlog(6, "cmd_comment: FTN netmail reply to=[%s] addr=[%s] reply=[%s]",
                ftn_to_name, ftn_to_addr,
                ftn_reply_msgid[0] ? ftn_reply_msgid : "(none)");
        }
    }

    /*
     * Incoming FTN netmail can always be read, but outgoing replies
     * require the separate FTN posting option.
     */
    if (is_netmail_reply && !ENABLE_FTN_POSTING) {
        output("\n%s\n\n", MSG_NONETMAIL);
        free_text_entry(&te);
        return 0;
    }

    /*
     * Internet mail replies require outbound e-mail support.
     * Local mail and FTN netmail use separate controls.
     */

    if (!Current_conf && !commentuid && !is_netmail_reply &&
        !ENABLE_EMAIL) {
        output("\n%s\n\n", MSG_OUTBOUND_EMAIL_OFF);
        free_text_entry(&te);
        return 0;
    }
            /*
            * Only mail and Usenet replies need an email address extracted from From:.
            * Imported FTN texts also have author 0, but use an FTN address instead.
            *
            * modified on 2026-06-20, PL
            */
            if (!commentuid && !is_ftn_reply && !is_netmail_reply) {
        /* Extract mail recipient from From: lines in body for mail replies */
        tb = te.body;
        while (tb) {
            if ((ptr2 = strstr(tb->line, MSG_EMFROM)) != NULL)
                break;
            else if ((ptr2 = strstr(tb->line, MSG_EMFROM2)) != NULL)
                break;
            else if ((ptr2 = strstr(tb->line, MSG_EMFROM3)) != NULL)
                break;
            tb = tb->next;
        }
        if (!ptr2) {
            dlog(5, "cmd_comment: no From: marker found for mail reply");
        } else {
            ptr2 = ptr2 + strlen(MSG_EMFROM);
            ptr3 = strchr(ptr2, '@');
            if (!ptr3)
                ptr3 = strchr(ptr2, '!');
            if (ptr3) {
                while ((*ptr3 != ' ') && (*ptr3 != '<'))
                    ptr3--;
                ptr3++;
                ptr4 = strchr(ptr3, '>');
                if (!ptr4)
                    ptr4 = strchr(ptr3, ' ');
                if (ptr4) {
                    sav = *ptr4;
                    *ptr4 = '\0';
                }
                strcpy(mr, ptr3);
                if (ptr4)
                    *ptr4 = sav;
            } else {
                ptr3 = strchr(ptr2, '(');
                if (!ptr3)
                    ptr3 = strchr(ptr2, '<');
                if (ptr3) {
                    ptr3--;
                    sav = *ptr3;
                    *ptr3 = '\0';
                    strcpy(mr, ptr2);
                    *ptr3 = sav;
                } else
                    strcpy(mr, ptr2);
            }
            strcpy(tmp, mr);
            if (strip_string(tmp, "@+.-_%") != 0 || tmp[0] == '-') {
                dlog(4, "cmd_comment: bad mail address parsed: [%s]", mr);
                output("\n%s\n\n", MSG_BADAD);
                free_text_entry(&te);
                return 0;
            }
            mailrec = mr;
            dlog(7, "cmd_comment: mail reply to=[%s]", mailrec);
        }
    }
	strlcpy(th.subject, thtmp->subject, sizeof(th.subject)); /* 2026-06-20 PL */
	free_text_entry(&te);

    if (Current_conf)
        conf = Current_conf;
    else
        conf = commentuid - (commentuid * 2);

    /* Prepare new header for comment */
    th.num = 0L;
    th.author = Uid;
    th.comment_num = commenttext;
    th.comment_conf = 0;
    th.comment_author = commentuid;
    th.size = 0;
    th.time = 0;
    th.type = TYPE_TEXT;
    strcpy(fname, Home);
    strcat(fname, EDIT_FILE);
    dlog(7, "cmd_comment: edit file path=[%s]", fname);
    if (Current_conf || !commentuid)
        output("\n");
    else
        disp_note(commentuid);

    /* Decide target conference for the comment */
    if (Current_conf) {
        ce = get_conf_struct(conf);
        if (ce->comconf) {
            ul = get_confrc_struct(conf);
            right = conf_right(ul, Uid, ce->type, ce->creator);
            free_userlist(ul);
            if (right == 0) {
                nc = ce->comconf;
                th.comment_conf = conf;
                ce2 = get_conf_struct(ce->comconf);
                output(MSG_CMNTMOVED);
                output(ce2->name);
                output(".\n\n");
                dlog(6, "cmd_comment: comment moved to comconf=%d (%s)", ce->comconf, ce2->name);
            } else {
                nc = Current_conf;
            }
        } else
            nc = Current_conf;
        ptr = &nc;
    } else {
        nc = conf;
        ptr = NULL;
    }

    if (nc > 0) {
        ce = get_conf_struct(nc);

        if (ce != NULL &&
            conf_is_news(ce->type) &&
            !ENABLE_USENET_POSTING) {
            dlog(5, "cmd_comment: Usenet posting disabled");
            output("\n%s\n\n", MSG_USENET_POSTING_OFF);
            return 0;
        }
        if (ce != NULL &&
            conf_is_ftn(ce->type) &&
            !ENABLE_FTN_POSTING) {
            dlog(5, "cmd_comment: FTN posting disabled");
            output("\n%s\n\n", MSG_NOFTN);
            return 0;
        }
    }

#ifndef POSTING_OK
    if (nc > 0) {
        ce = get_conf_struct(nc);
        if (ce != NULL && conf_is_external(ce->type) &&
            !conf_is_news(ce->type) && !conf_is_ftn(ce->type)) {
            dlog(5, "cmd_comment: external conf but POSTING_OK not defined -> MSG_NONEWS");
            output("\n%s\n\n", MSG_NONEWS);
            return 0;
        }
    }
#endif

    if (nc > 0) {
        ce = get_conf_struct(nc);

        if (ce != NULL && conf_is_news(ce->type))
            show_post_warning(POST_INFO, "POST_INFO");
        else if (ce != NULL && conf_is_ftn(ce->type))
            show_post_warning(POST_FTNINFO, "POST_FTNINFO");
    }

    dlog(6, "cmd_comment: display_header subject=[%s] nc=%d mailrec=%s",
         th.subject, nc, mailrec ? mailrec : "(null)");
    display_header(&th, Subject_change, nc, 0, mailrec);

    if (line_ed(fname, &th, conf, 1, allow, ptr, mailrec) == NULL) {
        dlog(5, "cmd_comment: editor returned NULL -> MSG_TEXTREM");
        output("\n%s\n\n", MSG_TEXTREM);
        return 0;
    }

    /* News comment or local/mail branches */
    if (nc > 0) {
        ce = get_conf_struct(nc);
        if (conf_is_news(ce->type)) {
            th.author = 0;
            dlog(6, "cmd_comment: NEWS reply mode (author=0)");
        }
    }
    if (commentuid || (th.author && nc)) {
        /* Save local comment */
        if ((savednum = save_text(fname, &th, nc)) == -1) {
            dlog(3, "cmd_comment: save_text failed -> MSG_CONFMISSING");
            output("\n%s\n\n", MSG_CONFMISSING);
            return -1;
        }
        dlog(6, "cmd_comment: saved local comment num=%ld in conf=%d", savednum, nc);
    } else if (!nc) {
        /* Mail / FTN netmail reply branch */
        if ((fd = open_file(fname, 0)) == -1) {
            dlog(2, "cmd_comment: open_file edit file failed: %s", fname);
            return -1;
        }
        if ((inbuf = read_file(fd)) == NULL) {
            dlog(2, "cmd_comment: read_file edit file failed: %s", fname);
            return -1;
        }
        if (close_file(fd) == -1) {
            dlog(3, "cmd_comment: close_file edit file failed: %s", fname);
            free(inbuf);
            return -1;
        }

        if (is_netmail_reply) {
            if (queue_ftn_netmail_reply(Uid, ftn_to_name, ftn_to_addr,
                    th.subject, inbuf, ftn_reply_msgid) != 0) {
                free(inbuf);
                output("%s\n\n", MSG_NONETMAIL);
                return -1;
            }

            if (Copy) {
                /*
                 * Keep local mail copy in SklaffKOM's internal SF7 format.
                 */
                make_ftn_mailcopy_recipient(ftn_to_name, ftn_to_addr,
                    tmpstr, sizeof(tmpstr));
                (void) save_mailcopy(tmpstr, th.subject, inbuf);
            }

            free(inbuf);
            unlink(fname);
            output("%s\n\n", MSG_NETMAILED);
            dlog(6, "cmd_comment: leave (queued FTN netmail reply to %s)",
                ftn_to_addr);
            return 0;
        }

        snprintf(cmdline, sizeof(cmdline), "%s %s", SENDMAIL_BIN, mailrec);
        dlog(6, "cmd_comment: MAIL start cmd=[%s]", cmdline);

        if ((pipe = (FILE *) popen(cmdline, "w")) == NULL) {
            dlog(2, "cmd_comment: popen MAIL failed");
            free(inbuf);
            output("%s\n\n", MSG_NOMAIL);
            return -1;
        }

        pw = getpwuid(Uid);
        snprintf(tmpstr, sizeof(tmpstr), "<%s@%s>", pw->pw_name, MACHINE_NAME);

        write_mail_utf8(pipe, tmpstr, mailrec, th.subject, inbuf);

        pclose(pipe);

        if (Copy) {
            /*
             * Keep local mail copy in SklaffKOM's internal SF7 format.
             */
            (void) save_mailcopy(mailrec, th.subject, inbuf);
        }
        free(inbuf);
        unlink(fname);
        output("%s\n\n", MSG_MAILED);
        dlog(6, "cmd_comment: leave (mailed reply to %s)", mailrec);
        return 0;

    } else {
        /* Usenet follow-up via inews */
        snprintf(refname, sizeof(refname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);
        dlog(6, "cmd_comment: building References from %s", refname);

        if ((fd = open_file(refname, 0)) == -1) {
            dlog(2, "cmd_comment: open_file ref failed: %s", refname);
            return -1;
        }
        if ((buf = read_file(fd)) == NULL) {
            dlog(2, "cmd_comment: read_file ref failed");
            return -1;
        }
        oldbuf = buf;
        if (close(fd) == -1) {
            dlog(3, "cmd_comment: close(ref) failed");
            return -1;
        }
        strcpy(reference, "");
        ptr4 = strstr(buf, MSG_MSGID);
        if (ptr4) {
            ptr4 = strchr(ptr4, '<');
            ptr2 = strchr(ptr4, '>');
            if (ptr4 && ptr2 && (ptr2 > ptr4)) {
                *ptr2 = '\0';
                strcpy(reference, (ptr4 + 1));
            }
        }
        dlog(7, "cmd_comment: References parsed=[%s]", (reference[0] ? reference : "(none)"));
        free(oldbuf);

        /* Build inews command; capture stderr if LOGLEVEL >= 8 */
#if defined(LOGLEVEL) && (LOGLEVEL >= 8)
        if (INEWS_ARGS[0]) {
            snprintf(cmdline, sizeof(cmdline),
                     "%s %s 2>/tmp/inews.err.%d",
                     INEWS_BIN, INEWS_ARGS, getpid());
        } else {
            snprintf(cmdline, sizeof(cmdline),
                     "%s 2>/tmp/inews.err.%d",
                     INEWS_BIN, getpid());
        }
#else
        if (INEWS_ARGS[0]) {
            snprintf(cmdline, sizeof(cmdline), "%s %s",
                     INEWS_BIN, INEWS_ARGS);
        } else {
            snprintf(cmdline, sizeof(cmdline), "%s", INEWS_BIN);
        }
#endif
        dlog(6, "cmd_comment: inews INEWS_BIN=[%s]", INEWS_BIN);
        dlog(6, "cmd_comment: inews INEWS_ARGS=[%s]", INEWS_ARGS);
        dlog(6, "cmd_comment: inews cmdline=[%s]", cmdline);
        dlog(7, "cmd_comment: env SERVER=[%s] NNTPSERVER=[%s] PATH=[%s]",
             getenv("SERVER") ? getenv("SERVER") : "(unset)",
             getenv("NNTPSERVER") ? getenv("NNTPSERVER") : "(unset)",
             getenv("PATH") ? getenv("PATH") : "(unset)");

        if ((pipe = (FILE *) popen(cmdline, "w")) == NULL) {
            dlog(2, "cmd_comment: popen inews failed");
            output("%s\n\n", MSG_NOINEWS);
            return -1;
        }
        pw = getpwuid(Uid);
		snprintf(uname, sizeof(uname), "%s <%s@%s>",
    		user_name(Uid, tmp), pw->pw_name, MACHINE_NAME);
        snprintf(group, sizeof(group), "%s %s", MSG_NGROUP, conf_name(nc, tmp));
        dlog(7, "cmd_comment: uname=[%s] newsgroup=[%s] subject=[%s]", uname, conf_name(nc, tmp), th.subject);

        if ((fd = open_file(fname, 0)) == -1) {
            dlog(2, "cmd_comment: open_file edit file failed: %s", fname);
            return -1;
        }
        if ((inbuf = read_file(fd)) == NULL) {
            dlog(2, "cmd_comment: read_file edit file failed: %s", fname);
            return -1;
        }
        if (close_file(fd) == -1) {
            dlog(3, "cmd_comment: close_file edit file failed: %s", fname);
            return -1;
        }
        rc = read_sklaffrc(Uid);

{
    char *utf8_body = NULL;
    char *utf8_subject = NULL;
    char *utf8_uname = NULL;
    char *utf8_sig = NULL;

    utf8_body = sf7_to_utf8_dup(inbuf);
    utf8_subject = sf7_to_utf8_dup(th.subject);
    utf8_uname = sf7_to_utf8_dup(uname);

    if (rc && rc->sig[0]) {
        utf8_sig = sf7_to_utf8_dup(rc->sig);
    }

    if (!utf8_body || !utf8_subject || !utf8_uname ||
        ((rc && rc->sig[0]) && !utf8_sig)) {
        dlog(2, "cmd_comment: sf7_to_utf8_dup failed");

        free(utf8_body);
        free(utf8_subject);
        free(utf8_uname);
        free(utf8_sig);

        free(inbuf);
        if (rc != NULL) {
            free(rc);
        }

        pclose(pipe);
        return -1;
    }

    dlog(8, "cmd_comment: body bytes=%zu sig=%s", strlen(inbuf),
         (rc && rc->sig[0]) ? "yes" : "no");	

#if defined(LOGLEVEL) && (LOGLEVEL >= 9)
        /* Optional: dump full follow-up article to /tmp */
        {
            char dbgfile[256];
            FILE *dbg;
            snprintf(dbgfile, sizeof(dbgfile), "/tmp/sklaffkom-inews-reply-%d.txt", getpid());
            dbg = fopen(dbgfile, "w");
            if (dbg) {
                fprintf(dbg, "%s%s\n", MSG_EMFROM, utf8_uname);
                fprintf(dbg, "%s\n", group);
                fprintf(dbg, "%s <%s>\n", MSG_REFID, reference);
                fprintf(dbg, "%s%s\n\n", MSG_EMSUB, utf8_subject);
                fputs(utf8_body, dbg);
			if (utf8_sig && utf8_sig[0]) {
    			fputs("\n-- \n", dbg);
    			fputs(utf8_sig, dbg);
    			fputc('\n', dbg);
		}
                fclose(dbg);
                dlog(9, "cmd_comment: reply dump saved: %s", dbgfile);
            } else {
                dlog(8, "cmd_comment: reply dump fopen failed");
            }
        }
#endif /* LOGLEVEL >= 9 */

        /* Emit follow-up using your existing header text constants */
/* Emit follow-up using UTF-8 converted text */
fprintf(pipe, "%s%s\n", MSG_EMFROM, utf8_uname);
fprintf(pipe, "%s\n", group);
fprintf(pipe, "%s <%s>\n", MSG_REFID, reference);
fprintf(pipe, "%s%s\n", MSG_EMSUB, utf8_subject);
fprintf(pipe, "\n");
fprintf(pipe, "%s", utf8_body);

if (utf8_body[0] != '\0' && utf8_body[strlen(utf8_body) - 1] != '\n') {
    fprintf(pipe, "\n");
}

if (utf8_sig && utf8_sig[0]) {
    fprintf(pipe, "-- \n%s", utf8_sig);
    if (utf8_sig[strlen(utf8_sig) - 1] != '\n') {
        fprintf(pipe, "\n");
    }
}

        /* End of input to inews */
		/*
        dlog(7, "cmd_comment: sending EOT (^D) to inews");
        fputs("\004", pipe);
		*/
     free(utf8_body);
free(utf8_subject);
free(utf8_uname);
free(utf8_sig);

free(inbuf);
if (rc != NULL) {
    free(rc);
}       
                }   /* end UTF-8 conversion scope */


        {
            int pstat = pclose(pipe);
            dlog(6, "cmd_comment: inews pclose status=%d", pstat);
#ifdef WIFEXITED
            if (WIFEXITED(pstat)) dlog(7, "cmd_comment: inews exit=%d", WEXITSTATUS(pstat));
            if (WIFSIGNALED(pstat)) dlog(3, "cmd_comment: inews signaled sig=%d", WTERMSIG(pstat));
#endif
#if defined(LOGLEVEL) && (LOGLEVEL >= 8)
            {
                char errpath[64];
                snprintf(errpath, sizeof(errpath), "/tmp/inews.err.%d", getpid());
                dlog(8, "cmd_comment: inews stderr (if any): %s", errpath);
            }
#endif
        }

        unlink(fname);
        output("%s\n\n", MSG_POSTED);
        dlog(6, "cmd_comment: leave (posted follow-up via inews)");
        return 0;
    }

    /* After local save: update reply pointers if needed */
    if (Current_conf && (nc == conf)) {

        if ((fd = open_file(cname, OPEN_QUIET)) == -1) {
            dlog(3, "cmd_comment: reopen conf file failed: %s", cname);
            output("\n%s\n\n", MSG_NOTEXT);
            return 0;
        }
        if ((buf = read_file(fd)) == NULL) {
            dlog(3, "cmd_comment: reread conf file failed");
            output("\n%s\n\n", MSG_NOREAD);
            return 0;
        }
        i = strlen(buf) + LINE_LEN;
        nbuf = (char *) malloc(i);
        if (!nbuf) {
            sys_error("cmd_comment", 1, "malloc");
            return -1;
        }
        memset(nbuf, 0, i);

        snprintf(newline, sizeof(newline), "%ld:%d\n", savednum, Uid);
        strcpy(nbuf, buf);
        strcat(nbuf, newline);
        free(buf);

        critical();
        if (write_file(fd, nbuf) == -1) {
            dlog(3, "cmd_comment: write_file failed for reply pointer");
            output("\n%s\n\n", MSG_NOREPPTR);
            return 0;
        }
        if (close_file(fd) == -1) {
            dlog(3, "cmd_comment: close_file after write failed");
            return 0;
        }
        non_critical();
        dlog(6, "cmd_comment: reply pointer updated %ld:%d", savednum, Uid);
    }
		if (Current_conf) {
			mark_as_read(savednum, nc);

			/*
			* Export local FTN comments after the SklaffKOM text has been
			* saved and local reply pointers have been updated.  ftntoss
			* reads the saved SklaffKOM header and adds REPLY when the parent
			* text has an FTN-MSGID.
			*
			* modified on 2026-06-14, PL
			*/
        ce = get_conf_struct(nc);
        export_ftn_post_if_needed(ce, savednum); /* modified on 2026-06-14, PL */

        output("%s %ld %s\n\n", MSG_TEXTNAME, savednum, MSG_SAVED2);
        if (nc == Current_conf)
            Last_text = savednum;
        dlog(6, "cmd_comment: leave (saved local comment %ld)", savednum);
    } else {
        output("%s\n\n", MSG_SAVED);
        dlog(6, "cmd_comment: leave (saved to mailbox)");
    }
    return 0;
}

/*
 * cmd_display_commented - display commented text
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_display_commented(char *args)
{
    strcpy(args, MSG_REPLIED);
    cmd_read_text(args);
    return 0;
}

/*
 * cmd_display_last - display last read text in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_display_last(char *args)
{
    sprintf(args, "%ld", Last_text);
    cmd_read_text(args);
    return 0;
}

/*
 * cmd_display_rot13 - display last read text in conference (rot13)
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_display_rot13(char *args)
{
    sprintf(args, "%ld", Last_text);
    Rot13 = 1;
    cmd_read_text(args);
    return 0;
}

/*
 * cmd_mod_pinfo - modify personal information
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_pinfo(char *args)
{
    char u_name[255];
    char new_name[255];
    struct SKLAFFRC *rc;
    char str2[255];

    user_name(Uid, u_name);
    strlcpy(new_name, u_name, sizeof(new_name));

    rc = read_sklaffrc(Uid);



    if (rc != NULL) {
        output("\n%s %s.\n\n", MSG_MODPINFO, u_name);

        if (can_change_realname()) {
            output(MSG_INFOFULLNAME);
            input(u_name, new_name, 60, 0, 0, 0);
        }
//        output(MSG_MODPINFO2); /* upcoming feature */
/*
        output(MSG_INFOADDR);
        input(rc->user.adress, str2, 60, 0, 0, 0);
        strcpy(rc->user.adress, str2);

        output(MSG_INFOZIP);
        input(rc->user.postnr, str2, 60, 0, 0, 0);
        strcpy(rc->user.postnr, str2);

        output(MSG_INFOTELE1);
        input(rc->user.tele1, str2, 60, 0, 0, 0);
        strcpy(rc->user.tele1, str2);

        output(MSG_INFOTELE2);
        input(rc->user.tele2, str2, 60, 0, 0, 0);
        strcpy(rc->user.tele2, str2);

        output(MSG_INFOTELE3);
        input(rc->user.tele3, str2, 60, 0, 0, 0);
        strcpy(rc->user.tele3, str2);
*/
        output(MSG_INFOMAIL1);
        input(rc->user.email1, str2, 60, 0, 0, 0);
        strcpy(rc->user.email1, str2);
/*
        output(MSG_INFOMAIL2);
        input(rc->user.email2, str2, 60, 0, 0, 0);
        strcpy(rc->user.email2, str2);
*/
        output(MSG_INFOURL);
        input(rc->user.url, str2, 60, 0, 0, 0);
        strcpy(rc->user.url, str2);

        output(MSG_INFOTOWN);
        input(rc->user.ort, str2, 60, 0, 0, 0);
        strcpy(rc->user.ort, str2);
/*
        output(MSG_INFOORG);
        input(rc->user.org, str2, 60, 0, 0, 0);
        strcpy(rc->user.org, str2);
*/
        output("\n%s", MSG_SAVEINFO);
        input(MSG_YES, str2, 4, 0, 0, 0);
        down_string(str2);

        if (*str2 == MSG_YESANSWER) {

            if (can_change_realname() &&
                strcmp(u_name, new_name) != 0) {

                if (set_sklaff_user_name(Uid, new_name) == -1) {
                    output("\n%s\n\n", MSG_REALNAMEFAIL);
                    free(rc);
                    return 0;
                }

                if (set_unix_realname(new_name) == -1) {
                /*
                 * Unix name change failed. Restore SklaffKOM's copy.
                 */
                if (set_sklaff_user_name(Uid, u_name) == -1)
                    sys_error("cmd_mod_pinfo", 1,
                        "restore user name");

                output("\n%s\n\n", MSG_REALNAMEFAIL);
                free(rc);
                return 0;
            }
        }
            write_sklaffrc(Uid, rc);
            output("\n%s\n\n", MSG_INFOSAVED);
       } else {
            free(rc);
            output("\n%s\n\n", MSG_INFONOSAVE);
        }
    }
    return 0;
}

/*
 * cmd_show_status - show status for an object
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_show_status(char *args)
{
    int i_tmp, flag, num;
    char *u_name, *c_name, *tmpname;
    static LINE cname, uname;

    flag = USER;
    num = -1;

    rtrim(args);
    c_name = cname;
    u_name = uname;
    if (strlen(args) == 0) {
        num = Uid;
    } else {
        tmpname = expand_name(args, CONF | USER, 0, &i_tmp);
        if (!tmpname) {
            return 0;
        }
        switch (i_tmp) {
        case USER:
            strcpy(u_name, tmpname);
            num = user_uid(u_name);
            break;
        case CONF:
            strcpy(c_name, tmpname);
            num = conf_num(c_name);
            flag = CONF;
        }
    }

    return show_status(num, flag, STATUS_INTERNAL);
}

/*
 * cmd_say - tell a user something
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_say(char *args)
{
    char tmpname[81], *name;
    LINE msg;
    int xit, uid, w;

    w = 0;

    while ((args[w]) && (args[w] != ',')) {
        w++;
    }

    strncpy(tmpname, args, w);
    tmpname[w] = 0;
    rtrim(tmpname);
    if (!strlen(tmpname)) {
        output
            ("\n%s\n\n", MSG_NOUNAME);
        return 0;
    }
    if ((name = expand_name(tmpname, ACTIVE, 0, NULL)) == NULL) {
        return 0;
    }
    if ((uid = user_uid(name)) == -1) {
        return 0;
    }
    output("\n");

    user_name(Uid, tmpname);

    if (args[w] == ',') {
        send_msg(uid, MSG_SAY, &args[w + 1], 1);
        output("\n");
    } else {
        xit = 0;
        do {
            display_msg(0);
            output(MSG_MSGPROMPT);
            Interrupt_input = 2;
            input("", msg, 77 - strlen(tmpname), 0, 1, 0);
            Interrupt_input = 0;
            rtrim(msg);
            if (strlen(msg)) {
                if (send_msg(uid, MSG_SAY, msg, 2) == -1) {
                    xit = 1;
                }
                output("\n");
            } else {
                xit = 1;
            }
        } while (!xit);
        output("\n");
    }
    strcpy(Overflow, "");
    return 0;
}

/*
 * cmd_yell - tell all users something
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_yell(char *args)
{
    int xit, nl;
    LINE msg;

    rtrim(args);
    output("\n");
    if (strlen(args)) {
        send_msg_to_all(MSG_YELL, args);
        output("\n");
    } else {
        xit = 0;
        nl = 1;
        do {
            display_msg(0);
            output(MSG_MSGPROMPT);
            Interrupt_input = 2;
            input("", msg, 65, 0, 1, 0);
            Interrupt_input = 0;
            rtrim(msg);
            if (strlen(msg)) {
                output("\n");
                if (send_msg_to_all(MSG_YELL, msg) == -1) {
                    nl = 0;
                    xit = 1;
                } else {
                    output("\n");
                }
            } else {
                xit = 1;
            }
        } while (!xit);
        if (nl)
            output("\n");
    }
    return 0;
}

/*
 * cmd_mod_note - modify users note
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_note(char *args)
{
    int u_num, j;
    struct SKLAFFRC *rc;
    char user_home[255];
    char *ptr, *nbuf;
    struct TEXT_HEADER th;
    int fd;
    char *func_name = "cmd_mod_note";

    (void)args;

    u_num = Uid;

    rc = read_sklaffrc(u_num);
    if (rc == NULL)
        return -1;

    (void) user_dir(u_num, user_home);
    strcat(user_home, TMP_NOTE);

    if ((fd = create_file(user_home)) == -1) {
        sys_error(func_name, 3, "create_file");
        free(rc);
        return -1;
    }

    j = strlen(rc->note) + LINE_LEN;

    if ((nbuf = malloc(j)) == NULL) {
        close_file(fd);
        free(rc);
        sys_error(func_name, 1, "malloc");
        return -1;
    }

    memset(nbuf, 0, j);
    strcpy(nbuf, rc->note);

    critical();

    if (write_file(fd, nbuf) == -1) {
        close_file(fd);
        non_critical();
        free(rc);
        unlink(user_home);
        sys_error(func_name, 2, "write_file");
        return -1;
    }

    if (close_file(fd) == -1) {
        non_critical();
        free(rc);
        unlink(user_home);
        sys_error(func_name, 3, "close_file");
        return -1;
    }

    non_critical();

    output("\n");

    /*
     * line_ed() == 0 means that editing was cancelled.
     * Do not rewrite sklaffrc in that case.
     */
    if (line_ed(user_home, &th, 0, 1, 0, NULL, NULL) == 0) {
        unlink(user_home);
        free(rc);
        output("\n");
        return 0;
    }

    if ((fd = open_file(user_home, 0)) == -1) {
        unlink(user_home);
        free(rc);
        sys_error(func_name, 4, "open_file");
        return -1;
    }

    if ((ptr = read_file(fd)) == NULL) {
        close_file(fd);
        unlink(user_home);
        free(rc);
        sys_error(func_name, 5, "read_file");
        return -1;
    }

    close_file(fd);
    unlink(user_home);

    if (strlen(ptr) >= sizeof(rc->note)) {
        free(ptr);
        free(rc);
        output("\n%s\n\n", MSG_EDITTOOLONG);
        return 0;
    }

    strcpy(rc->note, ptr);
    free(ptr);

    if (write_sklaffrc(Uid, rc) == -1)
        return -1;

    free(rc);

    output("\n%s\n\n", MSG_NOTESAVED);

    return 0;
}


/*
 * cmd_mod_sig - modify users news/FTN signature
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_sig(char *args)
{
    int u_num, j;
    struct SKLAFFRC *rc;
    char user_home[255];
    char *ptr, *nbuf;
    struct TEXT_HEADER th;
    int fd;
    char *func_name = "cmd_mod_sig";

    (void)args;

    u_num = Uid;

    rc = read_sklaffrc(u_num);
    if (rc == NULL)
        return -1;

    (void) user_dir(u_num, user_home);
    strcat(user_home, TMP_NOTE);

    if ((fd = create_file(user_home)) == -1) {
        sys_error(func_name, 3, "create_file");
        free(rc);
        return -1;
    }

    j = strlen(rc->sig) + LINE_LEN;

    if ((nbuf = malloc(j)) == NULL) {
        close_file(fd);
        free(rc);
        sys_error(func_name, 1, "malloc");
        return -1;
    }

    memset(nbuf, 0, j);
    strcpy(nbuf, rc->sig);

    critical();

    if (write_file(fd, nbuf) == -1) {
        close_file(fd);
        non_critical();
        free(rc);
        unlink(user_home);
        sys_error(func_name, 2, "write_file");
        return -1;
    }

    if (close_file(fd) == -1) {
        non_critical();
        free(rc);
        unlink(user_home);
        sys_error(func_name, 3, "close_file");
        return -1;
    }

    non_critical();

    output("\n");

    if (line_ed(user_home, &th, 0, 1, 0, NULL, NULL) == 0) {
        unlink(user_home);
        free(rc);
        output("\n");
        return 0;
    }

    if ((fd = open_file(user_home, 0)) == -1) {
        unlink(user_home);
        free(rc);
        sys_error(func_name, 4, "open_file");
        return -1;
    }

    if ((ptr = read_file(fd)) == NULL) {
        close_file(fd);
        unlink(user_home);
        free(rc);
        sys_error(func_name, 5, "read_file");
        return -1;
    }

    close_file(fd);
    unlink(user_home);

    if (strlen(ptr) >= sizeof(rc->sig)) {
        free(ptr);
        free(rc);
        output("\n%s\n\n", MSG_EDITTOOLONG);
        return 0;
    }

    strcpy(rc->sig, ptr);
    free(ptr);

    if (write_sklaffrc(Uid, rc) == -1)
        return -1;

    free(rc);

    output("\n%s\n\n", MSG_SIGSAVED);

    return 0;
}


/*
 * cmd_mod_plan - modify user's Unix ~/.plan file
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_plan(char *args)
{
    char user_home[255];
    char *plantext = NULL;
    char *ptr = NULL;
    char *nbuf;
    struct TEXT_HEADER th;
    int fd;
    int j;
    char *func_name = "cmd_mod_plan";

    (void)args;

    /*
     * Existing SklaffKOM users may predate automatic .plan creation.
     * Make sure the file exists before trying to read it.
     */
    if (plan_ensure(Uid) == -1) {
        output("\n%s\n\n", MSG_PLANERROR);
        return 0;
    }

    if (plan_read(Uid, &plantext) == -1) {
        output("\n%s\n\n", MSG_PLANERROR);
        return 0;
    }

    /*
     * Use SklaffKOM's ordinary temporary editor file.  The real ~/.plan
     * file is only touched by plan.c, which performs the UID drop and
     * filesystem safety checks.
     */
    (void) user_dir(Uid, user_home);
    strcat(user_home, TMP_NOTE);

    if ((fd = create_file(user_home)) == -1) {
        free(plantext);
        sys_error(func_name, 1, "create_file");
        return -1;
    }

    j = strlen(plantext) + LINE_LEN;

    if ((nbuf = malloc(j)) == NULL) {
        close_file(fd);
        free(plantext);
        sys_error(func_name, 2, "malloc");
        return -1;
    }

    memset(nbuf, 0, j);
    strcpy(nbuf, plantext);
    free(plantext);

    critical();

    if (write_file(fd, nbuf) == -1) {
        close_file(fd);
        non_critical();
        unlink(user_home);
        sys_error(func_name, 3, "write_file");
        return -1;
    }

    if (close_file(fd) == -1) {
        non_critical();
        unlink(user_home);
        sys_error(func_name, 4, "close_file");
        return -1;
    }

    non_critical();

    output("\n");

    if (line_ed(user_home, &th, 0, 1, 0, NULL, NULL) == 0) {
        unlink(user_home);
        output("\n");
        return 0;
    }

    if ((fd = open_file(user_home, 0)) == -1) {
        unlink(user_home);
        sys_error(func_name, 5, "open_file");
        return -1;
    }

    if ((ptr = read_file(fd)) == NULL) {
        close_file(fd);
        unlink(user_home);
        sys_error(func_name, 6, "read_file");
        return -1;
    }

    close_file(fd);
    unlink(user_home);

    if (plan_write(Uid, ptr) == -1) {
        free(ptr);
        output("\n%s\n\n", MSG_PLANERROR);
        return 0;
    }

    free(ptr);

    output("\n%s\n\n", MSG_PLANSAVED);

    return 0;
}

 /*
 * cmd_mod_timeout - modify users timeout period
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_timeout(char *args)
{
    struct SKLAFFRC *rc;
    LINE subba;
    int intime;

    rc = read_sklaffrc(Uid);
    if (rc) {
        output("\n%s", MSG_ASKTIMEOUT);
        strcpy(subba, "");
        input(subba, subba, LINE_LEN, 0, 0, 0);
        if (*subba == '\0') {
            output("\n");
            return 0;
        }
        intime = atoi(subba);
        if (intime < 0)
            intime = 0;
        snprintf(subba, sizeof(subba), "%d", intime);
        output("\n%s %d %s\n\n", MSG_TIMESET, intime, MSG_MINUTES);
        strcpy(rc->timeout, subba);
        if (rc->timeout[0] != '\0') {
            Timeout = atoi(rc->timeout);
            if (Timeout) {
                alarm(60 * Timeout);
            }
        } else {
            Timeout = 0;
        }
        write_sklaffrc(Uid, rc);
    }
    return 0;
}

 /*
 * cmd_mod_login - modify users login commands
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_login(char *args)
{
    int u_num, j;
    char u_name[255];
    struct SKLAFFRC *rc;
    char user_home[255];
    char *ptr, *nbuf;
    struct TEXT_HEADER th;
    int fd;
    char *func_name = "cmd_mod_login";

    u_num = Uid;
    user_name(u_num, u_name);

    rc = read_sklaffrc(u_num);
    if (rc != NULL) {
        (void) user_dir(u_num, user_home);
        strcat(user_home, TMP_NOTE);
        if ((fd = create_file(user_home)) == -1) {
            sys_error(func_name, 3, "open_file (LOCAL_SKLAFFRC)");
        }
        j = strlen(rc->login) + LINE_LEN;
        if ((nbuf = malloc(j)) == NULL) {
            sys_error("cmd_mod_login", 1, "malloc");
            return -1;
        }
        memset(nbuf, 0, j);
        strcpy(nbuf, rc->login);
        critical();
        write_file(fd, nbuf);;
        close_file(fd);
        non_critical();

        output("\n");
        if (line_ed(user_home, &th, 0, 1, 0, NULL, NULL) == 0) {        /* FIX */
            unlink(user_home);
            output("\n");
        } else {
            if ((fd = open_file(user_home, 0)) == -1) {
                sys_error(func_name, 4, "haffo");
            }
            if ((ptr = read_file(fd)) == NULL) {
                sys_error("haffo", 3, "baffo");
                return 0;
            }
            close_file(fd);
            unlink(user_home);
            strcpy(rc->login, ptr);
            free(ptr);
        }

        write_sklaffrc(Uid, rc);

    }
    return 0;
}

/*
 * cmd_delete_text - delete text from database
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_delete_text(char *args)
{
    LONG_LINE fname;
    int fd;
    char *buf, *oldbuf;
    struct TEXT_ENTRY te;
    struct TEXT_HEADER *th;
    long num;

    num = parse_text(args);

    if (!num) {
        return 0;
    }
    if (Current_conf > 0) {
        snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, Current_conf, num);
    } else {
        snprintf(fname, sizeof(fname), "%s/%ld", Mbox, num);
    }

    if ((fd = open_file(fname, OPEN_QUIET)) == -1) {
        output("\n%s\n\n", MSG_NOTEXT);
        return 0;
    }
    if ((buf = read_file(fd)) == NULL) {
        output("\n%s\n\n", MSG_NOREAD);
        return 0;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        return 0;
    }
	buf = get_text_entry(buf, &te);
    if (buf == NULL) {
        free(oldbuf);
        output("\n%s\n\n", MSG_NOREAD);
        return 0;
    }

    th = &te.th;
     /*
     * In the private mailbox, the logged-in user owns the mailbox even when
     * imported mail/netmail has author 0.  In ordinary conferences, keep the
     * old author check.
     *
     * modified on 2026-07-09, PL
     */
    if (Current_conf > 0 && th->author != Uid) {
        output("\n%s\n\n", MSG_NOTALLOW);
        free(oldbuf);
        return 0;
    }
    unlink(fname);
    free(oldbuf);
    output("\n%s %ld %s\n\n", MSG_TEXTNAME, num, MSG_DELETED);
    return 0;
}

/*
 * cmd_unread_text - mark text as unread when user logs out
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_unread_text(char *args)
{
    long textnum;
    LONG_LINE cname;

    Change_prompt = 1;
    if (*args == '\0') {
        if (!Last_text) {
            output("\n%s\n\n", MSG_ERRTNUM);
            return 0;
        } else {
            textnum = Last_text;
        }

    } else {
        textnum = parse_text(args);
    }

    if (Current_conf > 0) {
        snprintf(cname, sizeof(cname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);
    } else {
        snprintf(cname, sizeof(cname), "%s/%ld", Mbox, textnum);
    }

    if (file_exists(cname) == -1) {
        output("\n%s\n\n", MSG_NOTEXT);
        return 0;
    }
    if (textnum > 0) {
        push_unread(Current_conf, textnum);
        output("\n%s %ld %s\n\n", MSG_TEXTNAME, textnum, MSG_EXITUNREAD);
    }
    return 0;
}

/*
 * cmd_list_member - list members of conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_member(char *args)
{
    int fd, count, x, confnum;
    struct UEL *ue_list, *top;
    struct UEN *namelist, *topname;
    struct USER_ENTRY ue2;
    struct CONFS_ENTRY ce;
    LINE name, confsfile;
    char *buf, *oldbuf, *buf2, *oldbuf2, *confname;

    if (*args && args) {
        confname = expand_name(args, CONF, 0, NULL);
        if (!confname) {
            return 0;
        } else {
            confnum = conf_num(confname);
        }
    } else {
        confnum = Current_conf;
    }

    if (!confnum) {
        output("\n%s\n\n", MSG_ONLYMEMBER);
        return 0;
    }
    if ((fd = open_file(USER_FILE, 0)) == -1) {
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        return -1;
    }
    if (close_file(fd) == -1) {
        return -1;
    }
    oldbuf = buf;

    conf_name(confnum, name);
    output("\n%s %s:\n\n", MSG_FOLLMEM, name);

    ue_list = NULL;
    top = NULL;
    count = 0;
    while (buf) {
        buf = get_user_entry(buf, &ue2);
        if (buf) {
            user_dir(ue2.num, confsfile);
            strcat(confsfile, CONFS_FILE);

            if (file_exists(confsfile) != -1) {

                if ((fd = open_file(confsfile, 0)) == -1) {
                    return -1;
                }
                if ((buf2 = read_file(fd)) == NULL) {
                    return -1;
                }
                oldbuf2 = buf2;

                if (close_file(fd) == -1) {
                    return -1;
                }
                while (buf2) {
                    buf2 = get_confs_entry(buf2, &ce);
                    free_confs_entry(&ce);
                    if (ce.num == confnum)
                        break;
                }

                free(oldbuf2);
            } else {
                ce.num = -1;
            }

            if (ce.num == confnum) {

                if (ue_list) {
                    ue_list->next = (struct UEL *) malloc
                        (sizeof(struct UEL) + 1);
                    if (ue_list->next == NULL) {
                        sys_error("list_user", 1, "malloc");
                        return -1;
                    }
                    ue_list = ue_list->next;
                    user_name(ue2.num, ue_list->ue.name);
                    ue_list->next = NULL;
                } else {
                    ue_list = (struct UEL *) malloc
                        (sizeof(struct UEL) + 1);
                    if (ue_list == NULL) {
                        sys_error("list_user", 1, "malloc");
                        return -1;
                    }
                    top = ue_list;
                    user_name(ue2.num, ue_list->ue.name);
                    ue_list->next = NULL;
                }
                count++;
            }
        }
    }

    free(oldbuf);
    namelist = sort_user(top, count);
    if (namelist) {
        topname = namelist;
        for (x = 0; x < count; x++) {
            if (output("%s\n", namelist->name) == -1)
                break;
            namelist++;
        }
        free(topname);
    }
    output("\n");
    return 0;
}

/*
 * cmd_list_subj - list subjects in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_subj(char *args)
{
    return (list_subj(args));
}

/*
 * cmd_change_cname - change name and description (PL 2025-10-25) of a conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_change_cname(char *args)
{
    int fd, c_num;
    int existing_num; /* PL 2026-08-04 collission check bug fixed */
    char *buf, *tmpbuf, *origbuf;
    struct CONF_ENTRY ce;
    LINE confname, oldname, newname;

    if ((args == NULL) || (!strlen(args))) {
        c_num = Current_conf;
        strcpy(args, conf_name(c_num, confname));
    } else {
        args = expand_name(args, CONF, 0, NULL);
        c_num = conf_num(args);
        if (c_num == -1) {
            return 0;
        }
    }
    if (!c_num) {
        output("\n%s\n\n", MSG_NOCHMBOX);
        return 0;
    }
    if (!is_conf_creator(Uid, c_num)) {
        output("\n%s %s.\n\n", MSG_NOTCREATOR, args);
        return 0;
    }
    conf_name(c_num, oldname);
    output("\n%s", MSG_NEWNAME);
    input(oldname, newname, LINE_LEN, 0, 0, 0);
    ltrim(newname);
    if (!strlen(newname)) {
        output("\n%s\n\n", MSG_NOCHNAME);
        return 0;
    }
    if (strcmp(oldname, newname) == 0) {
        output("\n%s\n\n", MSG_NOCHNAME);
        return 0;
    }
    existing_num = conf_num(newname);

    if (existing_num > 0 && existing_num != c_num) {
        output("\n%s\n\n", MSG_ERRCNAME);
        return 0;
    }
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        return -1;
    }
    origbuf = buf;
    ce.num = 0;
    while ((buf = get_conf_entry(buf, &ce)) != NULL) {
        if (ce.num == c_num) {
            break;
        }
    }
    if (ce.num != c_num) {
        output("\n%s\n\n", MSG_CONFMISSING);
        free(origbuf);
        close_file(fd);
        return -1;
    }
    strcpy(ce.name, newname);
    if ((tmpbuf = replace_conf(&ce, origbuf)) == NULL) {
        output("\n%s\n\n", MSG_CONFMISSING);
        return -1;
    }
    if (write_file(fd, tmpbuf) == -1) {
        return -1;
    }
    if (close_file(fd) == -1) {
        return -1;
    }
    output("\n%s %s.\n\n", MSG_PRESNAME, newname);
    return 0;
}

/*
 * cmd_change_comc - change the reply conference of a conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_change_comc(char *args)
{
    int fd, c_num, n_num;
    char *buf, *tmpbuf, *origbuf, *expanded_name;
    struct CONF_ENTRY ce, *ce2;
    LINE confname, oldname, newname;

    if ((args == NULL) || (!strlen(args))) {
        c_num = Current_conf;
        strcpy(args, conf_name(c_num, confname));
    } else {
        args = expand_name(args, CONF, 0, NULL);
        c_num = conf_num(args);
        if (c_num == -1) {
            return 0;
        }
    }
    if (!c_num) {
        output("\n%s\n\n", MSG_WRONGCONF);
        return 0;
    }
    if (!is_conf_creator(Uid, c_num)) {
        output("\n%s %s.\n\n", MSG_NOTCREATOR, args);
        return 0;
    }
    ce2 = get_conf_struct(c_num);
    if (ce2->comconf)
        conf_name(ce2->comconf, oldname);
    else
        conf_name(c_num, oldname);

    output("\n%s", MSG_NEWCOM);
    input(oldname, newname, LINE_LEN, 0, 0, 0);

    if (!strlen(newname)) {
        output("\n%s\n\n", MSG_NOCHNAME);
        return 0;
    }
    if (strcmp(oldname, newname) == 0) {
        output("\n%s\n\n", MSG_NOCHNAME);
        return 0;
    }
    if ((expanded_name = expand_name(newname, CONF, 1, NULL)) == NULL) {
        output("\n%s\n\n", MSG_WRONGCONF);
        return 0;
    }
    n_num = conf_num(expanded_name);
    if (n_num <= 0) {
        output("\n%s\n\n", MSG_WRONGCONF);
        return 0;
    }
    if (!is_conf_creator(Uid, c_num)) {
        output("\n%s %s.\n\n", MSG_NOTCREATOR, oldname);
        return 0;
    }
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        return -1;
    }
    origbuf = buf;
    ce.num = 0;
    while ((buf = get_conf_entry(buf, &ce)) != NULL) {
        if (ce.num == c_num) {
            break;
        }
    }
    if (ce.num != c_num) {
        output("\n%s\n\n", MSG_CONFMISSING);
        free(origbuf);
        close_file(fd);
        return -1;
    }
    if (n_num == c_num)
        n_num = 0;
    ce.comconf = n_num;
    if ((tmpbuf = replace_conf(&ce, origbuf)) == NULL) {
        output("\n%s\n\n", MSG_CONFMISSING);
        return -1;
    }
    if (write_file(fd, tmpbuf) == -1) {
        return -1;
    }
    if (close_file(fd) == -1) {
        return -1;
    }
    output("\n%s %s.\n\n", MSG_COMCNAME, expanded_name);
    return 0;
}

/*
 * cmd_delete_conf - delete conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_delete_conf(char *args)
{
    int fd, c_num;
    char *buf, *origbuf, *tmpbuf, *mbuf, *oldmbuf;
    LINE confname, answer;
    LONG_LINE newname;
    struct CONF_ENTRY ce;

    if ((args == NULL) || (!strlen(args))) {
        c_num = Current_conf;
        strcpy(args, conf_name(c_num, confname));
    } else {
        args = expand_name(args, CONF, 0, NULL);
        c_num = conf_num(args);
        if (c_num == -1) {
            return 0;
        }
    }
    if (!c_num) {
        output("\n%s\n\n", MSG_NODELMBOX);
        return 0;
    }
    if (!is_conf_creator(Uid, c_num)) {
        output("\n%s %s.\n\n", MSG_NOTCREATOR, args);
        return 0;
    }
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        return -1;
    }
    if ((mbuf = read_file(fd)) == NULL) {
        return -1;
    }
    oldmbuf = mbuf;

    if (close_file(fd) == -1) {
        return -1;
    }
    while ((mbuf = get_conf_entry(mbuf, &ce)) != NULL) {
        if (ce.comconf == c_num)
            break;
    }

    free(oldmbuf);

    if (ce.comconf == c_num) {
        output("\n%s\n\n", MSG_COMEXT);
        return 0;
    }
    output("\n%s %s? ", MSG_DELCONF, args);
    input("", answer, 4, 0, 0, 0);
    down_string(answer);
    if (*answer && (answer[0] == MSG_YESANSWER)) {
        strcpy(confname, args);

        /*
         * The conference is already unambiguously resolved as c_num.
         * Do not call cmd_unsubscribe(), since that would run the name
         * through expand_name() a second time.
         *
         * modified on 2026-08-04, PL
         */
        if (unsubscribe_conf_num(c_num, confname) == -1)
            return -1;
        if ((fd = open_file(CONF_FILE, 0)) == -1) {
            return -1;
        }
        if ((buf = read_file(fd)) == NULL) {
            return -1;
        }
        origbuf = buf;
        ce.num = 0;
        while ((buf = get_conf_entry(buf, &ce)) != NULL) {
            if (ce.num == c_num) {
                break;
            }
        }
        if (ce.num != c_num) {
            output("\n%s\n\n", MSG_CONFMISSING);
            free(origbuf);
            close_file(fd);
            return -1;
        }
        snprintf(newname, sizeof(newname), "%s %d (%s) (%s)", MSG_CONFCALL, c_num,
            ce.name, MSG_DELETED2);
        strncpy(ce.name, newname, (LINE_LEN - 1));
        ce.name[LINE_LEN - 1] = 0;
        ce.time = 0;
        ce.type = 2;
        ce.creator = -1;
        if ((tmpbuf = replace_conf(&ce, origbuf)) == NULL) {
            output("\n%s\n\n", MSG_CONFMISSING);
            return -1;
        }
        critical();
        if (write_file(fd, tmpbuf) == -1) {
            return -1;
        }
        if (close_file(fd) == -1) {
            return -1;
        }
        snprintf(newname, sizeof(newname), "%s/%d%s", SKLAFF_DB, ce.num, CONFRC_FILE);
        if ((fd = open_file(newname, 0)) == -1)
            return -1;
        if ((buf = read_file(fd)) == NULL)
            return -1;
        strcpy(buf, "");
        if (write_file(fd, buf) == -1)
            return -1;
        if (close_file(fd) == -1)
            return -1;
        non_critical();
        output("%s %s %s\n\n", MSG_CONFNAME, confname, MSG_PURGED);
    } else {
        output("\n");
    }
    return 0;
}

/*
 * output_flag_line - display one complete flag line
 * args: flag value and localized description
 *
 * The complete line is sent through one output() call so that paging
 * cannot separate the on/off status from the flag description.
 */

static void
output_flag_line(int value, const char *description)
{
    output("%-4s%s\n",
        value ? MSG_ON : MSG_OFF,
        description);
}

/*
 * cmd_list_flags - list current flags and status
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_flags(char *args)
{
    if (args && *args) {
        output("\n%s\n\n", MSG_NOARG);
        return 0;
    }

    output("\n");

    output_flag_line(Utf8, MSG_FLAG19F);
    output_flag_line(Ibm, MSG_FLAG0F);
    output_flag_line(Iso8859, MSG_FLAG1F);
    output_flag_line(Mac, MSG_FLAG2F);
    output_flag_line(Present, MSG_FLAG3F);
    output_flag_line(Shout, MSG_FLAG4F);
    output_flag_line(End_default, MSG_FLAG5F);
    output_flag_line(Say, MSG_FLAG6F);
    output_flag_line(Subject_change, MSG_FLAG7F);
    output_flag_line(Space, MSG_FLAG8F);
    output_flag_line(Copy, MSG_FLAG9F);
    output_flag_line(Author, MSG_FLAG10F);
    output_flag_line(Date, MSG_FLAG11F);
    output_flag_line(Beep, MSG_FLAG12F);
    output_flag_line(Clear, MSG_FLAG13F);
    output_flag_line(Header, MSG_FLAG14F);
    output_flag_line(Special, MSG_FLAG15F);
    output_flag_line(Presbeep, MSG_FLAG16F);
    output_flag_line(Old_who, MSG_FLAG17F);
    output_flag_line(Ansi_output, MSG_FLAG18F);
    output_flag_line(Alternate_intro, MSG_FLAG20F);
    output_flag_line(Rookie_mode, MSG_FLAG21F);
    output_flag_line(Start_mailbox, MSG_FLAG22F);

#if ENABLE_IBOL && IBOL_LOGOUT_COUNT > 0
    output_flag_line(Ibol_logout, MSG_FLAG23F);
#endif

    output("\n");
    return 0;
}
/*
 * cmd_on_flag - turn on flag
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_on_flag(char *args)
{
    turn_flag(1, args);
    return 0;
}

/*
 * cmd_off_flag - turn off flag
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_off_flag(char *args)
{
    turn_flag(0, args);
    return 0;
}

/*
 * cmd_info - show system information file
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_info(char *args)
{
    (void)args;

    output("\n");
    display_info();
    output("\n");

    return 0;
}

/* TEMP: verbose help debugging; comment out to silence */
/* #define HELP_DEBUG 1 */

/*
 * cmd_long_help - show help about a specific command
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

/* (hopefully repaired 2025-08-21 to work with commands with more than one underscore) /PL */
int
cmd_long_help(char *args)
{
    static LINE tmp;         /* derived basename (e.g., "mod_numlines") */
    static LONG_LINE fname;  /* full path */
    const char *help_file;
    char *buf;
    int (*fcn) (), i, fd;

    if (args && *args) {
        fcn = parse(args, tmp);  /* tmp will hold normalized command text for parse */
        if (fcn) {
            for (i = 0; Par_ent[i].func[0]; i++) {
                if (fcn == Par_ent[i].addr) {
                    /*
                     * Derive help filename from the function name,
                     * without the "cmd_" prefix.
                     */
                    const char *sym = Par_ent[i].func;
                    const char *p = strstr(sym, "cmd_");

                    if (p) {
                        p += 4; /* skip "cmd_" */
                        strcpy(tmp, p);
                    } else {
                        /*
                         * Fallback: if there is an underscore, use
                         * everything after the first underscore.
                         */
                        const char *us = strchr(sym, '_');

                        if (us && us[1])
                            strcpy(tmp, us + 1);
                        else
                            strcpy(tmp, sym);
                    }

                    snprintf(fname, sizeof(fname), "%s/%s",
                             HELP_DIR, tmp);

#ifdef HELP_DEBUG
                    output("[HELP-DEBUG] func=\"%s\" args=\"%s\" "
                           "base=\"%s\" path=\"%s\"\n",
                           sym, (args ? args : ""), tmp, fname);
#endif

                    /*
                     * file_exists() returns -1 when the file
                     * does not exist.
                     */
                    if (file_exists(fname) == -1) {
#ifdef HELP_DEBUG
                        output("[HELP-DEBUG] not found: %s\n", fname);
#endif
                        output("\n%s\n\n", MSG_NOHELP);
                    } else {
                        if ((fd = open_file(fname, 0)) == -1) {
#ifdef HELP_DEBUG
                            output("[HELP-DEBUG] open_file() failed "
                                   "for %s\n", fname);
#endif
                            sys_error("cmd_long_help", 1,
                                      "open_file");
                            return -1;
                        }

                        if ((buf = read_file(fd)) == NULL) {
#ifdef HELP_DEBUG
                            output("[HELP-DEBUG] read_file() returned "
                                   "NULL for %s\n", fname);
#endif
                            sys_error("cmd_long_help", 2,
                                      "read_file");
                            (void) close_file(fd);
                            return -1;
                        }

                        if (close_file(fd) == -1) {
#ifdef HELP_DEBUG
                            output("[HELP-DEBUG] close_file() failed "
                                   "for %s\n", fname);
#endif
                            sys_error("cmd_long_help", 3,
                                      "close_file");
                            /* Continue; we still have buf. */
                        }

                        output("\n%s\n", MSG_COMMAND);

                        for (i = 0; Par_ent[i].func[0]; i++) {
                            if (fcn == Par_ent[i].addr)
                                output("  %s\n",
                                       Par_ent[i].cmd);
                        }

                        output("\n%s\n", buf);
                        free(buf);
                    }
                    break;
                }
            }
        } else {
#ifdef HELP_DEBUG
            output("[HELP-DEBUG] parse() did not resolve command: "
                   "\"%s\"\n", args);
#endif
            output("\n%s\n\n", MSG_NOHELP);
        }
    } else {
        /*
         * No arguments:
         *
         * Rookie mode displays the short introduction.
         * Otherwise retain the original general-help behaviour.
         */
        help_file = Rookie_mode ? ROOKIE_HELP : HELP_FILE;

#ifdef HELP_DEBUG
        output("[HELP-DEBUG] no args, Rookie=%d, help file: %s\n",
               Rookie_mode, help_file);
#endif

        /*
         * If the rookie help file is missing, fall back to the
         * ordinary general-help file rather than showing nothing.
         */
        if (file_exists(help_file) == -1 &&
            Rookie_mode &&
            file_exists(HELP_FILE) != -1) {
#ifdef HELP_DEBUG
            output("[HELP-DEBUG] ROOKIE_HELP missing; "
                   "falling back to HELP_FILE: %s\n",
                   HELP_FILE);
#endif
            help_file = HELP_FILE;
        }

        /*
         * Preserve the previous fallback if no suitable help file
         * exists at all.
         */
        if (file_exists(help_file) == -1) {
#ifdef HELP_DEBUG
            output("[HELP-DEBUG] help file missing; "
                   "falling back to cmd_help()\n");
#endif
            cmd_help(args);
        } else {
            if ((fd = open_file(help_file, 0)) == -1) {
#ifdef HELP_DEBUG
                output("[HELP-DEBUG] open_file() failed for %s\n",
                       help_file);
#endif
                sys_error("cmd_long_help", 1, "open_file");
                return -1;
            }

            if ((buf = read_file(fd)) == NULL) {
#ifdef HELP_DEBUG
                output("[HELP-DEBUG] read_file() returned NULL "
                       "for %s\n", help_file);
#endif
                sys_error("cmd_long_help", 2, "read_file");
                (void) close_file(fd);
                return -1;
            }

            if (close_file(fd) == -1) {
#ifdef HELP_DEBUG
                output("[HELP-DEBUG] close_file() failed for %s\n",
                       help_file);
#endif
                sys_error("cmd_long_help", 3, "close_file");
                /* Continue; we still have buf. */
            }

            output("\n%s\n", buf);
            free(buf);
        }
    }

    return 0;
}

/*
 * cmd_change_passwd - change password for user
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_change_passwd(char *args)
{
    sigset_t sigmask, oldsigmask;

    Change_prompt = 1;
    if (strlen(args)) {
        output("\n%s\n\n", MSG_NOARG);
        return 0;
    }
    output("\n");
    tty_reset();
    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGNAL_NEW_TEXT);
    sigaddset(&sigmask, SIGNAL_NEW_MSG);
    sigprocmask(SIG_BLOCK, &sigmask, &oldsigmask);
    if (fork()) {
        (void) wait(NULL);
    } else {
        execl(PASSWD_BIN, PASSWD_BIN, (char *) 0);
    }
    tty_raw();
    sigprocmask(SIG_UNBLOCK, &oldsigmask, NULL);
    output("\n");
    return 0;
}

/*
 * cmd_cls - clear screen
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_cls(char *args)
{
    printf("%c[H%c[J", 27, 27);
    fflush(stdout);
    Lines = 1;
    return 0;
}

/*
 * cmd_grep - search for a string in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_grep(char *args)
{
    LINE search;

    Change_prompt = 1;
    if (!args || (*args == '\0')) {
        output("\n%s", MSG_GREPPROMPT);
        input("", search, 70, 0, 0, 0);
    } else {
        strcpy(search, args);
    }

    if (*search == '\0') {
        output("\n%s\n\n", MSG_BADGREP);
        return 0;
    }
    if (!grep(Current_conf, search)) {
        output("\n%s\n", MSG_GREPNFOUND);
    }
    output("\n");
    return 0;
}

/*
 * cmd_global_grep - search for a string in all conferences
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_global_grep(char *args)
{
    LINE search, confname, confsname;
    int fd, length, res, foundany, cnum;
    struct CONFS_ENTRY cse;
    char *buf, *oldbuf;

    Change_prompt = 1;
    if (!args || (*args == '\0')) {
        output("\n%s", MSG_GREPPROMPT);
        input("", search, 70, 0, 0, 0);
    } else {
        strcpy(search, args);
    }

    if (*search == '\0') {
        output("\n%s\n\n", MSG_BADGREP);
        return 0;
    }
    strcpy(confsname, Home);
    strcat(confsname, CONFS_FILE);

    if ((fd = open_file(confsname, 0)) == -1) {
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        return -1;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        free(oldbuf);
        return -1;
    }
    res = 0;
    length = 0;
    foundany = 0;
    output("\n");
    while ((buf = get_confs_entry(buf, &cse)) != NULL) {
        conf_name(cse.num, confname);
        cnum = cse.num;         /* Added. OR 12/8/99 */
        free_confs_entry(&cse);
        if (buf) {
            while (length != 0) {
                output("\b \b");
                length--;
            }
/* conf_name(cse.num, confname); Moved up before the free. OR / 12/8/99 */
            output("%s", confname);
            fflush(stdout);
            /* res = grep(cse.num, search); Called after free. No good. OR */
            res = grep(cnum, search);
            if (!res) {
                length = strlen(confname);
            } else {
                foundany = 1;
                output("\n");
                if (res == 2) {
                    break;
                }
            }
        }
    }

    if (foundany) {
        if (res == 0) {
            while (length != 0) {
                output("\b \b");
                length--;
            }
        }
    } else {
        while (length != 0) {
            output("\b \b");
            length--;
        }
        output("%s\n\n", MSG_GGREPNFOUND);
    }
    free(oldbuf);
    return 0;
}

/*
 * cmd_licens - display GNU license
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_licens(char *args)
{
    int fd;
    char *buf;

    if ((fd = open_file(LICENS_FILE, OPEN_QUIET)) == -1) {
        return 0;
    }
    if ((buf = read_file(fd)) == NULL) {
        return 0;
    }
    if (close_file(fd) == -1) {
        return 0;
    }
    output("\n%s", buf);
    output("\n");
    free(buf);
    return 0;
}
#undef LOGTAG
#define LOGTAG "files"

static int
prepare_zmodem_child(void)
{
    uid_t euid = geteuid();
    gid_t egid = getegid();

/*
 * SklaffKOM runs setuid sklaff.  lrzsz refuses to run when
 * real and effective IDs differ, so normalize the transfer
 * child before exec.
 *
 * The effective UID is the SklaffKOM owner (sklaff), while
 * the caller's group is preserved.  SklaffKOM uses the group
 * ownership of created objects to identify their author.
 */
 
    if (setregid(egid, egid) == -1)
        return -1;

    if (setreuid(euid, euid) == -1)
        return -1;

    if (getuid() != geteuid() || getgid() != getegid())
        return -1;

    if (setenv("ZMODEM_RESTRICTED", "1", 1) == -1)
        return -1;

    return 0;
}
/*
 * cmd_upload - uploads file(s)
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_upload(char *args)
{
    LINE cwd, uploaded_name;
    LONG_LINE filed, tmpdir;
    struct stat st;
    int status;
    int uploaded_files = 0;
    pid_t pid, waited;

    dlog(6, "cmd_upload: enter args=[%s]",
         (args && *args) ? args : "(empty)");

    Change_msg = 1;
    Change_prompt = 1;

    uploaded_name[0] = '\0';

    if (LRZ_BIN[0] == '\0') {
        dlog(3, "cmd_upload: LRZ_BIN is empty");
        output(MSG_FILES_OFF "\n\n");
        return 0;
    }

    if (!Current_conf) {
        dlog(4, "cmd_upload: not in mailbox -> MSG_NOTINMBOX");
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }

    set_avail(Uid, 1);
    output("\n");

    if (getcwd(cwd, LINE_LEN) == NULL) {
        dlog(3, "cmd_upload: getcwd failed");
        set_avail(Uid, 0);
        return 0;
    }

    dlog(7, "cmd_upload: cwd=[%s]", cwd);

    signal(SIGNAL_NEW_TEXT, SIG_IGN);
    signal(SIGNAL_NEW_MSG, SIG_IGN);

    snprintf(filed, sizeof(filed), "%s/%d",
             FILE_DB, Current_conf);

    dlog(6, "cmd_upload: target dir=[%s]", filed);

    /*
     * FILE_DB must exist and be a directory.
     * The real BBS user does not need direct Unix access.
     */
    if (stat(FILE_DB, &st) == -1 ||
        !S_ISDIR(st.st_mode)) {
        dlog(3,
             "cmd_upload: FILE_DB missing or not a directory: %s",
             FILE_DB);
        output(MSG_FILE_DB_ER "\n\n");

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return 0;
    }
 
    /*
     * Ensure the real conference file directory exists.
     * It remains owned by the SklaffKOM account.
     */
    if (stat(filed, &st) == -1) {
        if (errno != ENOENT) {
            dlog(3,
                 "cmd_upload: stat failed for %s: %s",
                 filed, strerror(errno));
            output(MSG_FILE_DB_ER "\n\n");

            signal(SIGNAL_NEW_TEXT, baffo);
            signal(SIGNAL_NEW_MSG, newmsg);
            set_avail(Uid, 0);
            return 0;
        }

        dlog(7,
             "cmd_upload: dir missing, creating %s",
             filed);

        if (mkdir(filed, 0700) == -1) {
            dlog(3,
                 "cmd_upload: mkdir failed for %s: %s",
                 filed, strerror(errno));
            output(MSG_FILE_DB_ER "\n\n");

            signal(SIGNAL_NEW_TEXT, baffo);
            signal(SIGNAL_NEW_MSG, newmsg);
            set_avail(Uid, 0);
            return 0;
        }
    } else if (!S_ISDIR(st.st_mode)) {
        dlog(3,
             "cmd_upload: target exists but is not a directory: %s",
             filed);
        output(MSG_FILE_DB_ER "\n\n");

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return 0;
    }

    /*
     * Receive into a unique private directory below FILE_DB.
     * rz never writes directly into the real conference area.
     */
    if (snprintf(tmpdir, sizeof(tmpdir),
                 "%s/.upload-XXXXXX", FILE_DB) >=
        (int)sizeof(tmpdir)) {
        dlog(3,
             "cmd_upload: temporary upload path too long");
        output(MSG_FILE_DB_ER "\n\n");

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return 0;
    }

    if (mkdtemp(tmpdir) == NULL) {
        dlog(3,
             "cmd_upload: mkdtemp failed: %s",
             strerror(errno));
        output(MSG_FILE_DB_ER "\n\n");

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return 0;
    }

    /*
     * mkdtemp() creates mode 0700, but explicitly enforce our
     * expected mode and clear any inherited special bits.
     */
    if (chmod(tmpdir, 0700) == -1) {
        dlog(3,
             "cmd_upload: chmod failed for %s: %s",
             tmpdir, strerror(errno));

        (void)rmdir(tmpdir);

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        output(MSG_FILE_DB_ER "\n\n");
        return 0;
    }

    dlog(6,
         "cmd_upload: temporary upload dir=[%s]",
         tmpdir);

    if (chdir(tmpdir) == -1) {
        dlog(3,
             "cmd_upload: chdir failed to %s: %s",
             tmpdir, strerror(errno));

        (void)rmdir(tmpdir);

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        output(MSG_FILE_DB_ER "\n\n");
        return 0;
    }

    pid = fork();

    if (pid < 0) {
        dlog_with("files", 2,
                  "cmd_upload: fork failed");

        if (chdir(cwd) == -1) {
            dlog_errno_with(
                "files", 3,
                "cmd_upload: chdir back after fork failure");
        }

        (void)rmdir(tmpdir);

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return -1;
    }

    if (pid == 0) {
        /* child */
        char *execv_args[3];
        int i = 0;

        sig_reset();

        execv_args[i++] = (char *)LRZ_BIN;

        if (LRZ_ARGS[0])
            execv_args[i++] = (char *)LRZ_ARGS;

        execv_args[i] = NULL;

        if (prepare_zmodem_child() == -1) {
            dlog(2,
                 "cmd_upload: could not prepare ZMODEM child");
            _exit(126);
        }

        dlog(6,
             "cmd_upload: ZMODEM ids "
             "uid=%d euid=%d gid=%d egid=%d",
             (int)getuid(), (int)geteuid(),
             (int)getgid(), (int)getegid());

        dlog(6,
             "cmd_upload: execvp %s args=[%s]",
             LRZ_BIN, LRZ_ARGS);

        execvp(LRZ_BIN, execv_args);

        dlog(2,
             "cmd_upload: execvp failed for %s",
             LRZ_BIN, strerror(errno));

        _exit(127);
    }

    /*
     * Parent: wait specifically for our ZMODEM child.
     */
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);

    if (waited == -1) {
        dlog(2,
             "cmd_upload: waitpid failed: %s",
             strerror(errno));

        if (chdir(cwd) == -1)
            dlog(3,
                 "cmd_upload: chdir back failed: %s",
                 cwd);

        (void)rmdir(tmpdir);

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return -1;
    }

    /*
     * A transfer is successful only if rz exits normally with 0.
     */
    if (!WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        if (WIFEXITED(status)) {
            dlog(3,
                 "cmd_upload: child exit=%d",
                 WEXITSTATUS(status));
        } else if (WIFSIGNALED(status)) {
            dlog(3,
                 "cmd_upload: child signaled sig=%d",
                 WTERMSIG(status));
        }

        if (chdir(cwd) == -1)
            dlog(3,
                 "cmd_upload: chdir back failed: %s",
                 cwd);

        /*
         * rmdir succeeds if rz did not leave a partial file.
         * Otherwise the private directory remains for SysOp
         * inspection instead of deleting unknown partial data.
         */
        (void)rmdir(tmpdir);

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);

        output("\n" MSG_ULPRGMERROR "\n\n");
        return 0;
    }

    dlog(7, "cmd_upload: child exit=0");

    if (chdir(cwd) == -1) {
        dlog(3,
             "cmd_upload: chdir back to cwd failed: %s",
             cwd);

        signal(SIGNAL_NEW_TEXT, baffo);
        signal(SIGNAL_NEW_MSG, newmsg);
        set_avail(Uid, 0);
        return 0;
    }

    signal(SIGNAL_NEW_TEXT, baffo);
    signal(SIGNAL_NEW_MSG, newmsg);

    /*
     * Validate everything before importing anything.
     */
    {
        DIR *dp;
        struct dirent *de;
        struct stat dstst;
        char src[PATH_MAX];
        char dst[PATH_MAX];
        int invalid = 0;

        dp = opendir(tmpdir);

        if (dp == NULL) {
            dlog(3,
                 "cmd_upload: opendir failed for %s: %s",
                 tmpdir, strerror(errno));
            set_avail(Uid, 0);
            output(MSG_FILE_DB_ER "\n\n");
            return -1;
        }

        while ((de = readdir(dp)) != NULL) {
            if (!strcmp(de->d_name, ".") ||
                !strcmp(de->d_name, ".."))
                continue;

            /*
             * Hidden files are never valid uploads.
             * In particular, rz must never be able to install
             * something such as .index.
             */
            if (de->d_name[0] == '.') {
                dlog(3,
                     "cmd_upload: refusing hidden file [%s]",
                     de->d_name);
                invalid = 1;
                break;
            }

            if (snprintf(src, sizeof(src),
                         "%s/%s",
                         tmpdir, de->d_name) >=
                (int)sizeof(src) ||
                snprintf(dst, sizeof(dst),
                         "%s/%s",
                         filed, de->d_name) >=
                (int)sizeof(dst)) {
                dlog(3,
                     "cmd_upload: uploaded filename too long");
                invalid = 1;
                break;
            }

            /*
             * Never follow symlinks or accept directories,
             * devices, sockets, FIFOs, etc.
             */
            if (lstat(src, &st) == -1 ||
                !S_ISREG(st.st_mode)) {
                dlog(3,
                     "cmd_upload: refusing non-regular file [%s]",
                     de->d_name);
                invalid = 1;
                break;
            }

            /*
             * Existing conference files must never be replaced.
             */
            if (lstat(dst, &dstst) == 0) {
                dlog(3,
                     "cmd_upload: destination already exists [%s]",
                     de->d_name);
                invalid = 1;
                break;
            }

            if (errno != ENOENT) {
                dlog(3,
                     "cmd_upload: cannot check destination %s: %s",
                     de->d_name, strerror(errno));
                invalid = 1;
                break;
            }

            if (uploaded_files == 0 &&
                strlen(de->d_name) < sizeof(uploaded_name)) {
                strlcpy(uploaded_name, de->d_name,
                        sizeof(uploaded_name));
            }

            uploaded_files++;
        }

        closedir(dp);

        if (invalid || uploaded_files == 0) {
            if (uploaded_files == 0 && !invalid)
                dlog(3,
                     "cmd_upload: rz exited successfully "
                     "but received no files");

            set_avail(Uid, 0);
            output(MSG_FILE_DB_ER "\n\n");
            return 0;
        }

        /*
         * Import the validated files.
         *
         * tmpdir and filed are both below FILE_DB and therefore
         * on the same filesystem. link() gives us atomic
         * no-clobber semantics: an existing destination causes
         * the operation to fail instead of being overwritten.
         */
        dp = opendir(tmpdir);

        if (dp == NULL) {
            dlog(3,
                 "cmd_upload: second opendir failed for %s: %s",
                 tmpdir, strerror(errno));
            set_avail(Uid, 0);
            output(MSG_FILE_DB_ER "\n\n");
            return -1;
        }

        while ((de = readdir(dp)) != NULL) {
            if (!strcmp(de->d_name, ".") ||
                !strcmp(de->d_name, ".."))
                continue;

            snprintf(src, sizeof(src),
                     "%s/%s",
                     tmpdir, de->d_name);

            snprintf(dst, sizeof(dst),
                     "%s/%s",
                     filed, de->d_name);

            /*
             * Uploaded files belong to SklaffKOM and are private.
             * This also removes any executable or special bits.
             */
            if (chmod(src, 0600) == -1) {
                dlog(3,
                     "cmd_upload: chmod failed for %s: %s",
                     de->d_name, strerror(errno));
                closedir(dp);

                set_avail(Uid, 0);
                output(MSG_FILE_DB_ER "\n\n");
                return -1;
            }

            if (link(src, dst) == -1) {
                dlog(3,
                     "cmd_upload: import failed for [%s]: %s",
                     de->d_name, strerror(errno));
                closedir(dp);

                /*
                 * Some earlier files from a multi-file transfer
                 * may already have been imported. Rebuild the
                 * index so the file database remains consistent.
                 */
                (void)rebuild_index_file();

                set_avail(Uid, 0);
                output(MSG_FILE_DB_ER "\n\n");
                return -1;
            }

            if (unlink(src) == -1) {
                dlog(3,
                     "cmd_upload: unlink temporary file [%s] failed: %s",
                     de->d_name, strerror(errno));

                /*
                 * Roll back this individual destination if the
                 * temporary link could not be removed.
                 */
                if (unlink(dst) == -1) {
                    dlog(2,
                         "cmd_upload: rollback failed for [%s]: %s",
                         de->d_name, strerror(errno));
                }

                closedir(dp);
                (void)rebuild_index_file();

                set_avail(Uid, 0);
                output(MSG_FILE_DB_ER "\n\n");
                return -1;
            }

            dlog(6,
                 "cmd_upload: imported [%s] into %s",
                 de->d_name, filed);
        }

        closedir(dp);
    }

    /*
     * A successful import must leave the temporary directory empty.
     */
    if (rmdir(tmpdir) == -1) {
        dlog(3,
             "cmd_upload: could not remove temporary dir %s: %s",
             tmpdir, strerror(errno));

        /*
         * The actual upload is already installed at this point,
         * so rebuild the index before returning an error.
         */
        (void)rebuild_index_file();

        set_avail(Uid, 0);
        output(MSG_FILE_DB_ER "\n\n");
        return -1;
    }

    dlog(6, "cmd_upload: removed temporary dir %s",
         tmpdir);

    /*
     * Rebuild the conference file index only after the files
     * have been safely imported.
     */
    dlog(6, "cmd_upload: rebuild_index_file()");

    if (rebuild_index_file() == -1) {
        dlog(3,
             "cmd_upload: rebuild_index_file FAILED");
        output("\n%s\n\n",
               "Failed to rebuild index file.");
        set_avail(Uid, 0);
        return -1;
    }

   /*
    * Transfer and import are complete. The user is no longer
    * busy with ZMODEM before entering the interactive description.
    */
    set_avail(Uid, 0);

    output(MSG_SUCCESSUL "\n");

   /*
    * For the normal single-file upload, immediately let the user
    * describe the file. cmd_describe() expects the rebuilt .index,
    * so this must happen after rebuild_index_file().
    *
    * Multi-file ZMODEM transfers remain supported, but are not
    * automatically described here.
    */
    if (uploaded_files == 1 && uploaded_name[0] != '\0') {
    dlog(6,
         "cmd_upload: describing newly uploaded file [%s]",
         uploaded_name);

    (void)cmd_describe(uploaded_name);
    }

    dlog(6, "cmd_upload: leave OK");

    return 0;
    
}

/*
 * cmd_download - downloads file(s)
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_download(char *args)
{
    LINE fname, cwd;
    LONG_LINE filed;
    sigset_t sigmask, oldsigmask;

    dlog(6, "cmd_download: enter args=[%s]",
         (args && *args) ? args : "(empty)");

    Change_msg = 1;
    Change_prompt = 1;

    if (LSZ_BIN[0] == '\0') {
        dlog(4, "cmd_download: LSZ_BIN is empty, download disabled");
        output("\n%s\n\n", MSG_FILES_OFF);
        return 0;
    }

    if (!Current_conf) {
        dlog(4, "cmd_download: not in mailbox -> MSG_NOTINMBOX");
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }

    output("\n");

    if (*args == '\0') {
        output(MSG_FILENAME);
        input("", fname, LINE_LEN, 0, 0, 0);
        output("\n");
    } else {
        strcpy(fname, args);
    }

    if (*fname == '\0') {
        dlog(5, "cmd_download: empty filename -> cancel");
        return 0;
    }

    if (strchr(fname, '/') ||
        strchr(fname, ';') ||
        strchr(fname, ':') ||
        strchr(fname, '<') ||
        strchr(fname, '>') ||
        strchr(fname, '?') ||
        strchr(fname, '*') ||
        strchr(fname, '|') ||
        strchr(fname, '&')) {

        dlog(5, "cmd_download: bad filename rejected: [%s]", fname);
        output("%s\n\n", MSG_BADFNAME);
        return 0;
    }

    if (getcwd(cwd, LINE_LEN) == NULL) {
        dlog(3, "cmd_download: getcwd failed");
        return 0;
    }

    dlog(7, "cmd_download: cwd=[%s] file=[%s]", cwd, fname);

    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGNAL_NEW_TEXT);
    sigaddset(&sigmask, SIGNAL_NEW_MSG);
    sigprocmask(SIG_BLOCK, &sigmask, &oldsigmask);

    signal(SIGNAL_NEW_TEXT, SIG_IGN);
    signal(SIGNAL_NEW_MSG, SIG_IGN);

    set_avail(Uid, 1);

    snprintf(filed, sizeof(filed), "%s/%d",
             FILE_DB, Current_conf);

    dlog(6, "cmd_download: file dir=[%s]", filed);

    if (chdir(filed) == -1) {
        dlog(3, "cmd_download: chdir failed to %s", filed);
        sigprocmask(SIG_UNBLOCK, &oldsigmask, NULL);
        return 0;
    }

    dlog(7, "cmd_download: chdir -> %s", filed);

    pid_t pid = fork();

    if (pid < 0) {
        dlog_with("files", 2, "cmd_download: fork failed");

        if (chdir(cwd) == -1) {
            dlog_errno_with(
                "files", 3,
                "cmd_download: chdir back to cwd after fork failure");
        }

        sigprocmask(SIG_UNBLOCK, &oldsigmask, NULL);
        return -1;
    }

    if (pid == 0) {
        /* child */
        char *args_exec[4];
        int i = 0;

        sig_reset();

        /*
         * Build argument list dynamically so an empty LSZ_ARGS
         * does not become an empty argv entry.
         */
        args_exec[i++] = (char *)LSZ_BIN;

        if (LSZ_ARGS[0])
            args_exec[i++] = (char *)LSZ_ARGS;

        args_exec[i++] = fname;
        args_exec[i] = NULL;

        dlog(6,
             "cmd_download: execvp %s args=[%s] "
             "(euid=%d) with file=[%s]",
             LSZ_BIN, LSZ_ARGS, (int)geteuid(), fname);

        if (prepare_zmodem_child() == -1) {
            dlog(2, "cmd_download: could not prepare ZMODEM child");
            _exit(126);
        }
        
        dlog(6,
             "cmd_download: ZMODEM ids uid=%d euid=%d gid=%d egid=%d",
             (int)getuid(), (int)geteuid(),
             (int)getgid(), (int)getegid());

        execvp(LSZ_BIN, args_exec);

        dlog(2, "cmd_download: execvp failed for %s", LSZ_BIN);
        _exit(127);

    } else {
        int status = 0;

        dlog(6, "cmd_download: parent waiting pid=%d",
             (int)pid);

        waitpid(pid, &status, 0);

#ifdef WIFEXITED
        if (WIFEXITED(status))
            dlog(7, "cmd_download: child exit=%d",
                 WEXITSTATUS(status));

        if (WIFSIGNALED(status))
            dlog(3, "cmd_download: child signaled sig=%d",
                 WTERMSIG(status));
#endif
    }

    tty_raw();

    signal(SIGNAL_NEW_TEXT, baffo);
    signal(SIGNAL_NEW_MSG, newmsg);
    sigprocmask(SIG_UNBLOCK, &oldsigmask, NULL);

    if (chdir(cwd) == -1) {
        dlog(3, "cmd_download: chdir back failed to %s", cwd);
        return 0;
    }

    dlog(7, "cmd_download: chdir back -> %s", cwd);

    tty_raw();
    output("\n");

    set_avail(Uid, 0);

    dlog(6, "cmd_download: leave OK");

    return 0;
}

/*
 * cmd_list_files - lists files in current conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_list_files(char *args)
{
    LONG_LINE fn;
    struct FILE_ENTRY fe;
    char *buf, *oldbuf;
    struct stat fs;
    int fd;

    dlog(6, "cmd_list_files: enter args=[%s]", (args && *args) ? args : "(empty)");

    if (!Current_conf) {
        dlog(4, "cmd_list_files: not in mailbox -> MSG_NOTINMBOX");
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }

     /* New code 2025-07-26 to help sklaffkom find the .index file */
    snprintf(fn, sizeof(fn), "%s/%d/.index", FILE_DB, Current_conf);
    dlog(7, "cmd_list_files: index path=[%s]", fn);

    if ((fd = open_file(fn, OPEN_QUIET)) == -1) {
        dlog(5, "cmd_list_files: no .index -> MSG_NOFILES");
        output("\n%s\n\n", MSG_NOFILES);
        return 0;
    }

    if ((buf = read_file(fd)) == NULL) {
        dlog(3, "cmd_list_files: read_file .index failed");
        return -1;
    }
    oldbuf = buf;
    close_file(fd);

if (strlen(buf) < 2) {
    dlog(6, "cmd_list_files: .index empty -> MSG_NOFILES");
    output("\n%s\n\n", MSG_NOFILES);
    free(oldbuf);
    return 0;
}

/* We now have to compute length of filename column to avoid misalignment */
size_t namew = 0;
{
    char *scan = oldbuf;          /* do NOT use buf here */
    struct FILE_ENTRY tfe;
    while (scan) {
        scan = get_file_entry(scan, &tfe);
        if (scan) {
            size_t l = strlen(tfe.name);
            if (l > namew) namew = l;
        }
    }
    if (namew < 12) namew = 12;   /* min */
    if (namew > 32) namew = 32;   /* max to keep table reasonable */
}

/* header + separator */
output("\n%-*s  %8s  %s\n", (int)namew, "filnamn", "storlek", "beskrivning");
{
    int sep_len = (int)namew + 2 + 8 + 2 + 12;  /* name + 2sp + size + 2sp + some for desc */
    if (sep_len > 120) sep_len = 120;
    char sep[121];
    memset(sep, '-', sep_len);
    sep[sep_len] = '\0';
    output("%s\n", sep);
}


    while (buf != NULL) {
        buf = get_file_entry(buf, &fe);
        if (buf) {
            snprintf(fn, sizeof(fn), "%s/%d/%s", FILE_DB, Current_conf, fe.name);
            if (stat(fn, &fs) == -1) {
                dlog(5, "cmd_list_files: missing file on disk: %s (index says present)", fn);
                fs.st_size = 0;
            }
			char sz[16];
			human_size(fs.st_size, sz, sizeof(sz));
			if (output_ansi_fmt(BR_YELLOW"%-*s"DOT"  "CYAN"%8s"DOT"  "WHITE"%s\n"DOT, "%-*s  %8s  %s\n", (int)namew, fe.name, sz, safe_str(fe.desc)) == -1) {
    		dlog(3, "cmd_list_files: output interrupted");
    		break;
			}
        }
    }

    free(oldbuf);
    output("\n");
    dlog(6, "cmd_list_files: leave OK");
    return 0;
}

/*
 * cmd_describe - describes a file in current conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_describe(char *args)
{
    LINE fname;
    char fn[512];
    int fd;
    char *buf, *oldbuf, *nbuf;
    struct FILE_ENTRY fe;

    dlog(6, "cmd_describe: enter args=[%s]", (args && *args) ? args : "(empty)");

    if (!Current_conf) {
        dlog(4, "cmd_describe: not in mailbox -> MSG_NOTINMBOX");
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }
    output("\n");

    if (*args == '\0') {
        output(MSG_FILENAME);
        input("", fname, LINE_LEN, 0, 0, 0);
        output("\n");
    } else {
        strcpy(fname, args);
    }

    if (*fname == '\0') {
        dlog(5, "cmd_describe: empty filename -> cancel");
        return 0;
    }

    if (strchr(fname, '/') || strchr(fname, '*') || strchr(fname, '[')
        || strchr(fname, ']') || strchr(fname, '?')) {
        dlog(5, "cmd_describe: bad filename rejected: [%s]", fname);
        output("%s\n\n", MSG_BADFNAME);
        return 0;
    }
    snprintf(fn, sizeof(fn), "%s/%d/%s", FILE_DB, Current_conf, fname);
	dlog(7, "cmd_describe: target file path=[%.*s]",  (int)sizeof(fn)-1, fn);


    if (file_exists(fn) == -1) {
        dlog(5, "cmd_describe: file not found -> MSG_BADFILE");
        output("%s\n\n", MSG_BADFILE);
        return 0;
    }
    snprintf(fn, sizeof(fn), "%s/%d%s", FILE_DB, Current_conf, INDEX_FILE);
	dlog(7, "cmd_describe: index path=[%.*s]",        (int)sizeof(fn)-1, fn);

    if ((fd = open_file(fn, 0)) == -1) {
        dlog(3, "cmd_describe: open_file index failed");
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        dlog(3, "cmd_describe: read_file index failed");
        return -1;
    }
    oldbuf = buf;
    close_file(fd);

    /* Walk .index entries to find our file */
    while (buf != 0) {
        buf = get_file_entry(buf, &fe);
        if (buf && !strcmp(fname, fe.name)) {
            dlog(7, "cmd_describe: matched entry name=[%s] old_desc=[%s]",
                 fe.name, fe.desc);
            break;
        }
    }

    if (!buf) { /* Should never happen */
        dlog(4, "cmd_describe: entry for %s not found in index", fname);
        output("%s\n\n", MSG_BADFILE);
        free(oldbuf);
        return 0;
    }
    /* We make a safe working copy of the old description before freeing oldbuf */
    char newdesc[LINE_LEN];
    strncpy(newdesc, fe.desc, sizeof(newdesc) - 1);
    newdesc[sizeof(newdesc) - 1] = '\0';
    free(oldbuf);
    output("%s", MSG_DESCRIBE);
    input(newdesc, newdesc, 47, 0, 0, 0);
    output("\n");
    if (!strlen(newdesc)) {
        dlog(6, "cmd_describe: empty description -> cancel");
        return 0;
    }
	dlog(7, "cmd_describe: new desc for [%s]=[%s]", fname, newdesc);

    if ((fd = open_file(fn, 0)) == -1) {
        dlog(3, "cmd_describe: reopen index failed");
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        dlog(3, "cmd_describe: reread index failed");
        return -1;
    }
    oldbuf = buf;
    /* Safe splice: do not mutate oldbuf; rebuild prefix + new line + tail */
    {
        char name_with_colon[LINE_LEN + 2];
        snprintf(name_with_colon, sizeof(name_with_colon), "%s:", fname);

        char *line_start = strstr(oldbuf, name_with_colon);
        if (!line_start) {
            /* should not happen; keep original failure mode */
            free(oldbuf);
            return -1;
        }
        char *line_end = strchr(line_start, '\n');           /* may be NULL if last line */
        const char *tail = line_end ? (line_end + 1) : "";

        size_t prefix_len = (size_t)(line_start - oldbuf);
        char   new_line[1024];
        int    nw = snprintf(new_line, sizeof(new_line), "%s%s\n", name_with_colon, newdesc);

        if (nw < 0 || (size_t)nw >= sizeof(new_line)) {
            free(oldbuf);
            return -1;
        }
        size_t new_line_len = (size_t)nw;
        size_t tail_len     = strlen(tail);

        size_t new_len = prefix_len + new_line_len + tail_len + 1;
        nbuf = (char *)malloc(new_len);
        if (!nbuf) {
            sys_error("cmd_describe", 1, "malloc");
            free(oldbuf);
            return -1;
        }
        /* build nbuf = prefix + new_line + tail */
        memcpy(nbuf, oldbuf, prefix_len);
        memcpy(nbuf + prefix_len, new_line, new_line_len);
        memcpy(nbuf + prefix_len + new_line_len, tail, tail_len);
        nbuf[new_len - 1] = '\0';
    }
    //memset(nbuf, 0, i);

		if (write_file(fd, nbuf) == -1) {
        dlog(3, "cmd_describe: write_file failed");
        close_file(fd);
        free(oldbuf);
        return -1;
    }
    close_file(fd);
    free(oldbuf);
    dlog(6, "cmd_describe: leave OK");
    return 0;
}

/*
 * cmd_unlink - unlinks a file from current conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
*/

int
cmd_unlink(char *args)
{
    LINE fname;
    char fn[512];

    dlog(6, "cmd_unlink: enter args=[%s]", (args && *args) ? args : "(empty)");

    if (!Current_conf) {
        dlog(4, "cmd_unlink: not in mailbox -> MSG_NOTINMBOX");
        output("\n%s\n\n", MSG_NOTINMBOX);
        return 0;
    }
    output("\n");

    if (*args == '\0') {
        output(MSG_FILENAME);
        input("", fname, LINE_LEN, 0, 0, 0);
        output("\n");
    } else {
        strcpy(fname, args);
    }

    if (*fname == '\0') {
        dlog(5, "cmd_unlink: empty filename -> cancel");
        output("\n");
        return 0;
    }
    if (strchr(fname, '/') || strchr(fname, '*') || strchr(fname, '[')
        || strchr(fname, ']') || strchr(fname, '?')) {
        dlog(5, "cmd_unlink: bad filename rejected: [%s]", fname);
        output("%s\n\n", MSG_BADFNAME);
        return 0;
    }
    snprintf(fn, sizeof(fn), "%s/%d/%s", FILE_DB, Current_conf, fname);
    dlog(7, "cmd_unlink: target file path=[%s]", fn);
    dlog(6, "cmd_unlink: user=%d conf=%d file=[%s]", Uid, Current_conf, fname);

	int deleted_ok = 0;

	/* TOCTOU-safe unlink (delete) 2025-08-28 PL */
	if (unlink(fn) == -1) {
    if (errno == ENOENT) {
        output("%s\n\n", MSG_BADFILE);   /* consistent with previous behavior */
    }
    dlog_errno(3, "cmd_unlink: unlink failed");
	} else {
    dlog(6, "cmd_unlink: unlink OK");
    deleted_ok = 1;
	}

	dlog(6, "cmd_unlink: rebuild_index_file()");
	if (rebuild_index_file() == -1) {
    dlog(3, "cmd_unlink: rebuild_index_file FAILED");
	}
		/* Only tell the user it's deleted if it actually was */
	if (deleted_ok) {
    output("%s %s\n\n", fname, MSG_DELETED);
	}

	dlog(6, "cmd_unlink: leave (deleted_ok=%d)", deleted_ok);
	return 0;
	}

#undef LOGTAG
#define LOGTAG "commands"
/*
 * cmd_prio - puts conference first in conference list
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_prio(char *args)
{
    LINE confname;
    LONG_LINE confsname;
    struct CONFS_ENTRY ce;
    char *exp_confname, *buf, *oldbuf, *nbuf, *tmpbuf, saved;
    int conf, fd, i;

    if (args && *args) {
        strcpy(confname, args);
    } else {
        output("\n%s\n\n", MSG_NOCONFNAME);
        return 0;
    }
    exp_confname = expand_name(confname, SUBSCRIBED, 0, NULL);
    if (exp_confname) {
        conf = conf_num(exp_confname);
        if (!conf) {
            output("\n%s\n\n", MSG_NOPRIOMBOX);
            return 0;
        }
        strcpy(confsname, Home);
        strcat(confsname, CONFS_FILE);
        if ((fd = open_file(confsname, 0)) == -1)
            return -1;
        if ((buf = read_file(fd)) == NULL)
            return -1;
        oldbuf = buf;
        i = strlen(buf) + 1;
        nbuf = (char *) malloc(i);
        if (!nbuf) {
            sys_error("cmd_prio", 1, "malloc");
            return -1;
        }
        memset(nbuf, 0, i);
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        saved = *buf;
        *buf = '\0';
        strcpy(nbuf, oldbuf);
        *buf = saved;
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        while (buf != NULL) {
            if (ce.num == conf) {
                tmpbuf = buf;
                saved = *buf;
                *buf = '\0';
                tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf == '\n'))
                    tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf != '\n'))
                    tmpbuf--;
                if (tmpbuf > oldbuf)
                    tmpbuf++;
                strcat(nbuf, tmpbuf);
                *buf = saved;
            }
            buf = get_confs_entry(buf, &ce);
        }
        buf = oldbuf;
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        while (buf != NULL) {
            if (ce.num != conf && ce.num) {
                tmpbuf = buf;
                saved = *buf;
                *buf = '\0';
                tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf == '\n'))
                    tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf != '\n'))
                    tmpbuf--;
                if (tmpbuf > oldbuf)
                    tmpbuf++;
                strcat(nbuf, tmpbuf);
                *buf = saved;
            }
            buf = get_confs_entry(buf, &ce);
            free_confs_entry(&ce);
        }
        free(oldbuf);
        critical();
        if (write_file(fd, nbuf) == -1)
            return -1;
        if (close_file(fd) == -1)
            return -1;
        non_critical();
        output("\n%s %s %s\n\n", MSG_CONFNAME, exp_confname, MSG_PRIO);
    }
    return 0;
}

/*
 * cmd_deprio - puts conference last in conference list
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_deprio(char *args)
{
    LINE confname;
    LONG_LINE confsname;
    struct CONFS_ENTRY ce;
    char *exp_confname, *buf, *oldbuf, *nbuf, *tmpbuf, saved;
    int conf, fd, i;

    if (args && *args) {
        strcpy(confname, args);
    } else {
        output("\n%s\n\n", MSG_NOCONFNAME);
        return 0;
    }
    exp_confname = expand_name(confname, SUBSCRIBED, 0, NULL);
    if (exp_confname) {
        conf = conf_num(exp_confname);
        if (!conf) {
            output("\n%s\n\n", MSG_NOPRIOMBOX);
            return 0;
        }
        strcpy(confsname, Home);
        strcat(confsname, CONFS_FILE);
        if ((fd = open_file(confsname, 0)) == -1)
            return -1;
        if ((buf = read_file(fd)) == NULL)
            return -1;
        oldbuf = buf;
        i = strlen(buf) + 1;
        nbuf = (char *) malloc(i);
        if (!nbuf) {
            sys_error("cmd_prio", 1, "malloc");
            return -1;
        }
        memset(nbuf, 0, i);
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        saved = *buf;
        *buf = '\0';
        strcpy(nbuf, oldbuf);
        *buf = saved;
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        while (buf != NULL) {
            if (ce.num != conf && ce.num) {
                tmpbuf = buf;
                saved = *buf;
                *buf = '\0';
                tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf == '\n'))
                    tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf != '\n'))
                    tmpbuf--;
                if (tmpbuf > oldbuf)
                    tmpbuf++;
                strcat(nbuf, tmpbuf);
                *buf = saved;
            }
            buf = get_confs_entry(buf, &ce);
            free_confs_entry(&ce);
        }
        buf = oldbuf;
        buf = get_confs_entry(buf, &ce);
        free_confs_entry(&ce);
        while (buf != NULL) {
            if (ce.num == conf) {
                tmpbuf = buf;
                saved = *buf;
                *buf = '\0';
                tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf == '\n'))
                    tmpbuf--;
                while ((tmpbuf > oldbuf) && (*tmpbuf != '\n'))
                    tmpbuf--;
                if (tmpbuf > oldbuf)
                    tmpbuf++;
                strcat(nbuf, tmpbuf);
                *buf = saved;
            }
            buf = get_confs_entry(buf, &ce);
            free_confs_entry(&ce);
        }
        free(oldbuf);
        critical();
        if (write_file(fd, nbuf) == -1)
            return -1;
        if (close_file(fd) == -1)
            return -1;
        non_critical();
        output("\n%s %s %s\n\n", MSG_CONFNAME, exp_confname, MSG_DEPRIO);
        return 0;
    }
    return 0;
}

/*
 * cmd_back_text - backs up <n> texts
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_back_text(char *args)
{
    long textnum, backed, numtexts;
    int conf;
    LINE fname;
    char *ptr;

    Change_prompt = 1;
    if (args && *args) {
        ptr = fname;
        numtexts = strtol(args, &ptr, 10);
        if ((ptr == args) || (numtexts <= 0)) {
            output("\n%s\n\n", MSG_ERRNUMT);
            return 0;
        }
        backed = 0;
        textnum = pop_read(&conf);
        while ((textnum != -1) && (numtexts > 0)) {
            backed++;
            numtexts--;
            mark_as_unread(textnum, conf);
            if (numtexts > 0)
                textnum = pop_read(&conf);
        }
        if (!backed)
            output("\n%s\n\n", MSG_BACK0);
        else if (backed == 1)
            output("\n%s\n", MSG_BACK1);
        else
            output("\n%ld %s\n", backed, MSG_BACK2);
        if (backed) {
            set_conf(conf);
            clear_comment();
            cmd_where(args);
        }
    } else
        output("\n%s\n\n", MSG_ERRNUMT);
    return 0;
}

/*
 * cmd_readall - reads all unread articles
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_readall(char *args)
{
    int oldlines, conf;
    long textnum, counter;

    Change_prompt = 1;
    Change_msg = 1;
    set_avail(Uid, 1);
    oldlines = Numlines;
    Numlines = 0;
    counter = 0;
    conf = 0;
    while (1) {
        textnum = pop_comment();
        if (textnum == -1)
            textnum = next_text(Current_conf);
        if (!textnum)
            conf = more_conf();
        if ((conf == -1) && (textnum <= 0))
            break;
        else if (textnum > 0) {
            display_text(Current_conf, textnum, 1, 0);
            mark_as_read(textnum, Current_conf);
            push_read(Current_conf, textnum);
            Current_text = textnum;
            Last_text = textnum;
            counter++;
        } else if (conf != -1) {
            set_conf(conf);
        }
    }
    if (!counter) {
        output("\n%s\n\n", MSG_NOTEXTLEFT);
    }
    Numlines = oldlines;
    Lines = 0;
    set_avail(Uid, 0);
    return 0;
}

/*
 * cmd_readsome - reads all unread articles in current conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_readsome(char *args)
{
    int oldlines;
    long textnum, counter;

    if (args && *args) {
        output("\n%s\n\n", MSG_NOARG);
        return 0;
    }
    Change_prompt = 1;
    Change_msg = 1;
    set_avail(Uid, 1);
    oldlines = Numlines;
    Numlines = 0;
    counter = 0;
    while (1) {
        textnum = pop_comment();
        if (textnum == -1)
            textnum = next_text(Current_conf);
        if (!textnum)
            break;
        if (textnum > 0) {
            display_text(Current_conf, textnum, 1, 0);
            mark_as_read(textnum, Current_conf);
            push_read(Current_conf, textnum);
            Current_text = textnum;
            Last_text = textnum;
            counter++;
        }
    }
    if (!counter) {
        output("\n%s\n\n", MSG_NOTEXTLEFT);
    }
    Numlines = oldlines;
    Lines = 0;
    set_avail(Uid, 0);
    return 0;
}

int
cmd_nethack(char *args)
{
    sigset_t sigmask, oldsigmask;

    if (!ENABLE_NETHACK) {
        output("\n%s\n\n", MSG_NETHACK_OFF);
        return 0;
    }

    Change_msg = 1;
    Change_prompt = 1;

    /* If still not found */
    if (access(NETHACK_BIN, X_OK) != 0) {
        output("\n"MSG_NETHACKER01"\n");
        return 0;
    }

    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGNAL_NEW_TEXT);
    sigaddset(&sigmask, SIGNAL_NEW_MSG);
    sigprocmask(SIG_BLOCK, &sigmask, &oldsigmask);
    signal(SIGNAL_NEW_TEXT, SIG_IGN);
    signal(SIGNAL_NEW_MSG, SIG_IGN);
    set_avail(Uid, 1);

    if (!fork()) {
        sig_reset();
        tty_reset();
        execl(NETHACK_BIN, NETHACK_BIN, NULL);
        perror("execl");
        _exit(1);
    } else {
        wait(NULL);
    }

    signal(SIGNAL_NEW_TEXT, baffo);
    signal(SIGNAL_NEW_MSG, newmsg);
    sigprocmask(SIG_UNBLOCK, &oldsigmask, NULL);
    tty_raw();
    output("\n");
    set_avail(Uid, 0);

    return 0;
}

/*
 * cmd_unreadsub - unreads all texts with a certain subject
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_unreadsub(char *args)
{
    char *buf, *oldbuf, *ptr, *save;
    LONG_LINE cname;
    LINE sub;
    long count, last, first, max;
    int fd;
    struct TEXT_ENTRY te;

    if (args && *args)
        strcpy(sub, args);
    else
        strcpy(sub, Sub);
    if (!strlen(sub)) {
        output("\n%s\n\n", MSG_NOSUBJ);
        return 0;
    }
    max = 1000000;
    down_string(sub);
    if ((ptr = strchr(sub, ',')) != NULL) {
        save = ptr;
        ptr--;
        while (*ptr == ' ')
            ptr--;
        if ((*ptr >= '0') && (*ptr <= '9')) {
            while ((*ptr != ' ') && (ptr > sub))
                ptr--;
            max = atol(ptr);
            strcpy(sub, save + 1);
            ltrim(sub);
        }
    }
    count = 0;
    first = first_text(Current_conf, Uid);
    last = last_text(Current_conf, Uid);
    while (last > first) {
        if (Current_conf > 0)
            snprintf(cname, sizeof(cname), "%s/%d/%ld", SKLAFF_DB, Current_conf, last);
        else
            snprintf(cname, sizeof(cname), "%s/%ld", Mbox, last);
        if (file_exists(cname) != -1 && (fd = open_file(cname, 0)) != -1) {
            if ((buf = read_file(fd)) == NULL)
                return -1;
            oldbuf = buf;
            close_file(fd);
            buf = get_text_entry(buf, &te);
            free_text_entry(&te);
            free(oldbuf);
            down_string(te.th.subject);
            if (strstr(te.th.subject, sub)) {
                count = count + mark_as_unread(last, Current_conf);
                if (count == max)
                    break;
            }
        }
        last--;
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_URONE);
        clear_comment();
        Change_prompt = 1;
    } else if (count == 0) {
        output("\n%s\n\n", MSG_URNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_URTEXT);
        clear_comment();
        Change_prompt = 1;
    }
    return 0;
}

/*
 * cmd_jumpsub - mark as read all texts with a certain subject
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_jumpsub(char *args)
{
    struct UR_STACK *start, *ptr, *saved;
    char *buf, *oldbuf;
    LONG_LINE cname;
    LINE sub;
    long num, count;
    int fd;
    struct TEXT_ENTRY te;

    if (args && *args)
        strcpy(sub, args);
    else
        strcpy(sub, Sub);
    if (!strlen(sub)) {
        output("\n%s\n\n", MSG_NOSUBJ);
        return 0;
    }
    down_string(sub);
    count = 0;
    start = NULL;
    while ((num = next_text(Current_conf)) != 0) {
        if (Current_conf > 0)
            snprintf(cname, sizeof(cname), "%s/%d/%ld", SKLAFF_DB, Current_conf, num);
        else
            snprintf(cname, sizeof(cname), "%s/%ld", Mbox, num);
        if (file_exists(cname) != -1 && (fd = open_file(cname, 0)) != -1) {
            if ((buf = read_file(fd)) == NULL)
                return -1;
            oldbuf = buf;
            close_file(fd);
            buf = get_text_entry(buf, &te);
            free_text_entry(&te);
            free(oldbuf);
            down_string(te.th.subject);
            if (!strstr(te.th.subject, sub)) {
                if (start)
                    saved = ptr;
                ptr = (struct UR_STACK *) malloc(sizeof(struct UR_STACK));
                if (!start)
                    start = ptr;
                else
                    saved->next = ptr;
                ptr->num = num;
                ptr->conf = Current_conf;
                ptr->next = NULL;
            } else
                count++;
        }
        mark_as_read(num, Current_conf);
    }

    /* unread all texts again */

    ptr = start;
    while (ptr != NULL) {
        mark_as_unread(ptr->num, ptr->conf);
        ptr = ptr->next;
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_JUMPONE);
        clear_comment();
        Change_prompt = 1;
    } else if (count == 0) {
        output("\n%s\n\n", MSG_JUMPNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_JUMPTEXT);
        clear_comment();
        Change_prompt = 1;
    }
    return 0;
}

/*
 * cmd_jumpuser - mark as read all texts by a specified user
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_jumpuser(char *args)
{
    struct UR_STACK *start, *ptr, *saved;
    char *buf, *oldbuf;
    LONG_LINE cname;
    char *expname;
    long num, count;
    int fd, jumpuid;
    struct TEXT_ENTRY te;
    struct CONF_ENTRY *ce;

    /*
     * External authors are not represented by ordinary local user IDs.
     * Until cmd_jumpuser knows how to handle News/FTN authors properly,
     * only allow it in local conferences.
     */
    if (Current_conf > 0) {
        ce = get_conf_struct(Current_conf);
        if (ce != NULL && conf_is_external(ce->type)) {
            output("\n%s\n\n", MSG_JUMPUSERLOCAL);
            return 0;
        }
    }

    if (args && *args) {
        expname = expand_name(args, USER, 0, NULL);
        if (!expname) {
            return 0;
        }
        jumpuid = user_uid(expname);
    } else {
        if (Current_author != -1)
            jumpuid = Current_author;
        else {
            output("\n%s\n\n", MSG_NOUNAME);
            return 0;
        }
    }


    count = 0;
    start = NULL;
    while ((num = next_text(Current_conf)) != 0) {
        if (Current_conf > 0)
            snprintf(cname, sizeof(cname), "%s/%d/%ld", SKLAFF_DB, Current_conf, num);
        else
            snprintf(cname, sizeof(cname), "%s/%ld", Mbox, num);
        if (file_exists(cname) != -1 && (fd = open_file(cname, 0)) != -1) {
            if ((buf = read_file(fd)) == NULL)
                return -1;
            oldbuf = buf;
            close_file(fd);
            buf = get_text_entry(buf, &te);
            free_text_entry(&te);
            free(oldbuf);
            if (te.th.author != jumpuid) {
                if (start)
                    saved = ptr;
                ptr = (struct UR_STACK *) malloc(sizeof(struct UR_STACK));
                if (!start)
                    start = ptr;
                else
                    saved->next = ptr;
                ptr->num = num;
                ptr->conf = Current_conf;
                ptr->next = NULL;
            } else
                count++;
        }
        mark_as_read(num, Current_conf);
    }

    /* unread all texts again */

    ptr = start;
    while (ptr != NULL) {
        mark_as_unread(ptr->num, ptr->conf);
        ptr = ptr->next;
    }

    if (count == 1) {
        output("\n%s\n\n", MSG_JUMPONE);
        clear_comment();
        Change_prompt = 1;
    } else if (count == 0) {
        output("\n%s\n\n", MSG_JUMPNONE);
    } else {
        output("\n%d %s\n\n", count, MSG_JUMPTEXT);
        clear_comment();
        Change_prompt = 1;
    }
    return 0;
}


/*
 * cmd_answermsg - answer last say received
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_answermsg(char *args)
{
    LINE msg;
    int xit, uid;
    struct MSG_LIST *current;

    uid = 0;
    for (current = mlist; current; current = current->prev) {
        /* if (current->me.type == MSG_SAY && current->me.num != Uid) { */
        /* Modification needed after change in cmd_list_says, OR 2000-01-13 */
        if (current->me.type == MSG_SAY && current->me.direct == 0) {
            uid = current->me.num;
            break;
        }
    }
    if (uid == 0) {
        output("\n%s\n\n", MSG_LASTMSGERR);
        return 0;
    }
    output("\n");
    if (args && *args != '\0') {
        send_msg(uid, MSG_SAY, args, 1);
        output("\n");
    } else {
        xit = 0;
        do {
            display_msg(0);
            output(MSG_MSGPROMPT);
            Interrupt_input = 2;
            input("", msg, 65, 0, 1, 0);
            Interrupt_input = 0;
            rtrim(msg);
            if (strlen(msg)) {
                if (send_msg(uid, MSG_SAY, msg, 2) == -1) {
                    xit = 1;
                }
                output("\n");
            } else {
                xit = 1;
            }
        } while (!xit);
        output("\n");
    }
    strcpy(Overflow, "");
    return 0;
}

/*
 * cmd_I - inform all users of your status
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_I(char *args)
{
    rtrim(args);
    output("\n");
    if (strlen(args)) {
        send_msg_to_all(MSG_I, args);
        output("\n");
    }
    return 0;
}

/*
 * cmd_my - inform all users of yours status
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_my(char *args)
{
    rtrim(args);
    output("\n");
    if (strlen(args)) {
        send_msg_to_all(MSG_MY, args);
        output("\n");
    }
    return 0;
}


int
cmd_alias(char *args)
{
    static LINE tmp, cmd, tmp2;
    int (*fcn) (), i, j;

    for (i = 0; (args[i]) && (args[i] != ','); i++);

    strncpy(tmp, args, i);
    tmp[i] = 0;
    rtrim(tmp);
    if (!strlen(tmp)) {
        output("\n%s\n\n", MSG_NOCMD);
        return 0;
    }
    if (args[i] != ',') {
        output("\n%s\n\n", MSG_NOALIAS);
        return 0;
    }
    strcpy(cmd, &args[i + 1]);
    rtrim(cmd);
    ltrim(cmd);

    fcn = parse(tmp, tmp2);
    if (fcn) {
        for (i = 0; Par_ent[i].func[0]; i++) {
            if (fcn == Par_ent[i].addr) {
                for (j = 0; Par_ent[j].func[0]; j++);
                strcpy(Par_ent[j].func, Par_ent[i].func);
                strcpy(Par_ent[j].cmd, cmd);
                strcpy(Par_ent[j].help, Par_ent[i].help);
                Par_ent[j].group = Par_ent[i].group;
                Par_ent[j].addr = Par_ent[i].addr;
                if (!Logging_in) {
                    output("\n%s %s %s %s.\n\n",
                        MSG_THECOMMAND,
                        Par_ent[i].cmd,
                        MSG_NOWHASALIAS,
                        Par_ent[j].cmd);
                }
                break;
            }
        }
    }
    return 0;
}

int
cmd_from(char *args)
{
    char newfrom[FROM_FIELD_LEN];

    rtrim(args);

    newfrom[0] = ' ';
    if (strlen(args) > 0)
        strncpy(newfrom + 1, args, FROM_FIELD_LEN - 2);
    else {
        newfrom[0] = '*';
        strncpy(newfrom + 1, get_hostname(), FROM_FIELD_LEN - 2);
    }
    newfrom[FROM_FIELD_LEN - 1] = 0;

    set_from(Uid, newfrom);

    if (!Logging_in) {
        /* output("\n%s%s.\n\n", MSG_YOUAREFROM, strlen(args) ? args :
         * MSG_NOWHERE); */
        output("\n%s%s.\n\n", MSG_YOUAREFROM, newfrom + 1);
    }
    return 0;
}

int
cmd_list_says(char *args)
{
    int max;

    rtrim(args);
    max = strlen(args) ? atoi(args) : 10;
    list_mlist(max, 1 << MSG_SAY);
    return 0;
}

int
cmd_list_yells(char *args)
{
    int max;

    rtrim(args);
    max = strlen(args) ? atoi(args) : 10;
    list_mlist(max, (1 << MSG_YELL) | (1 << MSG_SMS) | (1 << MSG_I) | (1 << MSG_MY));
    return 0;
}

/*
 * cmd_post_survey - post survey in conference
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_post_survey(char *args)
{
    LINE fname, cname;
    char *confname, *un;
    struct TEXT_HEADER th;
    int confid;
    long textnum;
    struct CONF_ENTRY *ce;
    LONG_LINE cmdline;
    FILE *pipe;
    struct tm reporttime;

    Change_prompt = 1;
    un = NULL;
    if (!args || (*args == '\0')) {
        strcpy(args, conf_name(Current_conf, cname));
        confid = Current_conf;
    } else {
        confname = expand_name(args, CONF, 0, NULL);
        if (!confname) {
            return 0;
        }
        confid = conf_num(confname);
    }

    if (!confid) {
        output("\n%s\n\n", MSG_NOSURVEYMBOX);
        return 0;
    }
    if (!member_of(Uid, confid)) {
        output("\n%s\n\n", MSG_NOSUB);
        return 0;
    }
    th.author = Uid;
    ce = get_conf_struct(confid);
    if (conf_is_external(ce->type)) {
        output("\n%s\n\n", MSG_NONEWS);
        return 0;
    }
    th.num = 0L;
    th.comment_num = 0;
    th.comment_conf = 0;
    th.comment_author = 0;
    th.size = 0;
    th.time = 0;
    th.type = TYPE_SURVEY;
    th.sh.n_questions = 0;
    strcpy(th.subject, "");
    strcpy(fname, Home);
    strcat(fname, EDIT_FILE);
    output("\n");
    display_header(&th, 1, confid, 0, un);
    if (strlen(th.subject) == 0) {
        output("\n");
        return 0;
    }
    if (line_ed(fname, &th, confid, 1, 1, NULL, un) == NULL) {
        output("\n%s\n\n", MSG_SURVEYREM);
        return 0;
    }
    th.sh.n_questions = get_no_survey_questions(fname);
    if (th.sh.n_questions == 0) {
        output("%s\n\n", MSG_NOQUESTFOUND);
        th.type = TYPE_TEXT;
    } else {
        th.sh.time = get_survey_time(th.time);
    }

    if ((textnum = save_text(fname, &th, confid)) == -1) {
        output("\n%s\n\n", MSG_CONFMISSING);
        return -1;
    }
    if (th.type == TYPE_SURVEY) {

        /* To be sure survey really is ready for reporting when survreport is
         * evetually run. */

        th.sh.time += 60;

        /* Get report time in tm struct form */

        memcpy(&reporttime, localtime(&(th.sh.time)), sizeof(struct tm));

        /* Build the necessary at command. Should be a variant of
         * 
         * echo "survreport <confid> <survno>" | at <time spec> 2> /dev/null
         * 
         * Exact format differs between platforms. */

#ifdef SOLARIS
        snprintf(cmdline, sizeof(cmdline), "%s '%s %d %ld' | %s -t %4d%02d%02d%02d%02d 2>/dev/null",
            ECHO_BIN, SURVREPORT, confid, textnum,
            AT_BIN,
            reporttime.tm_year + 1900,
            reporttime.tm_mon + 1,
            reporttime.tm_mday,
            reporttime.tm_hour,
            reporttime.tm_min);
#endif
#ifdef LINUX
        snprintf(cmdline, sizeof(cmdline), "%s '%s %d %ld' | %s %02d%02d%02d %02d%02d 2>/dev/null",
            ECHO_BIN, SURVREPORT, confid, textnum,
            AT_BIN,
            reporttime.tm_mday,
            reporttime.tm_hour,
            reporttime.tm_min,
            reporttime.tm_year,
            reporttime.tm_mon + 1);
#endif
#ifdef FREEBSD
        snprintf(cmdline, sizeof(cmdline), "%s '%s %d %ld' | %s %02d%02d %02d%02d%02d 2>/dev/null",
            ECHO_BIN, SURVREPORT, confid, textnum,
            AT_BIN,
            reporttime.tm_hour,
            reporttime.tm_min,
            reporttime.tm_mon + 1,
            reporttime.tm_mday,
            reporttime.tm_year);

#endif

        /* Restore report time */

        th.sh.time -= 60;

        /* output("Runs cmd: [%s]\n", cmdline); */

        /* Execute at command */

        if ((pipe = (FILE *) popen(cmdline, "r")) == NULL) {
            output("%s\n\n", MSG_NOAT);
            return -1;
        }
        pclose(pipe);
    }
    output("%s %ld %s\n\n",
        (th.type == TYPE_TEXT) ? MSG_TEXTNAME : MSG_SURVEYNAME,
        textnum, MSG_SAVED2);
    if (confid != Current_conf) {
        Last_text = 0;
    } else {
        Last_text = textnum;
    }

    /* Note, don't mark this as read if it was accepted as a survey. Author of
     * survey should take it himself in that case. */

    if (th.type == TYPE_TEXT)
        mark_as_read(textnum, confid);

    return 0;
}



int
cmd_read_last_text(char *args)
{
    strcpy(args, MSG_LASTREAD);
    cmd_read_text(args);
    return 0;
}


/*
 * cmd_survey_result - show full result of survey
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_survey_result(char *args)
{
    long textnum;

    textnum = parse_text(args);
    if (textnum)
        display_survey_result(Last_conf, textnum);
    return 0;
}

/*
 * cmd_survey_result - show full result of survey
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_reclaim_unread(char *args)
{
    long textnum;
    int conf, first_conf = -1, only_in_conf = -1;
    int count = 0;
    LINE confname;
    char *exp_confname;

    if (args && *args) {
        strcpy(confname, args);
        exp_confname = expand_name(confname, SUBSCRIBED, 0, NULL);
        if (exp_confname) {
            only_in_conf = conf_num(exp_confname);
        }
    }
    while (ustack) {
        ++count;
        textnum = pop_unread(&conf);
        if (only_in_conf == -1 || only_in_conf == conf) {
            if (first_conf == -1)
                first_conf = conf;
            mark_as_unread(textnum, conf);
        } else if (only_in_conf != -1) {
            --count;
            push_unread2(conf, textnum);
        }
    }
    while (ustack2) {
        textnum = pop_unread2(&conf);
        if (textnum > 0)
            push_unread(conf, textnum);
    }
    output(MSG_UNREADUNREAD, count);
    Change_prompt = 1;
    if (first_conf != -1) {
        set_conf(first_conf);
        clear_comment();
        cmd_where(args);
    } else {
        output("\n");
    }
    return 0;
}

/*
 * cmd_mod_numlines - set per-user terminal height (Numlines)
 * args: user arguments (args) — optional integer rows (10–200), 0 or 'A'/'a' for autodetect; if empty, run picker UX
 * ret: ok (0) or failure (-1)  [invalid value or could not save to sklaffrc]
 */
int
cmd_mod_numlines(char *args)
{
    LINE buf;
    int v;

    /* fast path: arg provided */
    if (args && *args) {
        /* trim */
        while (*args && isspace((unsigned char)*args)) args++;
        size_t alen = strlen(args);
        while (alen && isspace((unsigned char)args[alen - 1])) { args[--alen] = '\0'; }

        /* 'A'/'a' => auto-detect */
        if (alen == 1 && (args[0] == 'a' || args[0] == 'A')) {
            if (rc_set_scalar(Uid, "Numlines", "0") != 0) {
                output(MSG_NUMLNSFAIL);
                return -1;
            }
            Numlines = detect_terminal_lines();
            output(MSG_NUMLNSOK, Numlines);
            return 0;
        }

        /* numeric (0 => auto) */
        char *endp = NULL;
        long t = strtol(args, &endp, 10);
        while (endp && *endp && isspace((unsigned char)*endp)) endp++;

        if (endp != args && (!endp || *endp == '\0') && t == 0) {
            if (rc_set_scalar(Uid, "Numlines", "0") != 0) {
                output(MSG_NUMLNSFAIL);
                return -1;
            }
            Numlines = detect_terminal_lines();
            output(MSG_NUMLNSOK, Numlines);
            return 0;
        }

        if (endp == args || (endp && *endp) || t < 10 || t > 200) {
            output(MSG_NUMLNSERR);
            return 0;  /* don’t kick user out */
        }

        v = (int)t;  /* valid explicit value */
    } else {
        /* interactive countdown */
        int top = 80;
        int old_num = Numlines;
        int old_lines = Lines;

        /* temporarily disable paging */
        Numlines = 0;
        Lines = 0;

        output("\n");
        for (int n = top; n >= 2; n--) output("%d\n", n);
        output(MSG_NUMLNSHELLO);

        /* IMPORTANT: make initial value empty to avoid garbage */
        buf[0] = '\0';
        input(buf, buf, sizeof(buf)-1, 0, 0, 0);

        /* trim both ends */
        rtrim(buf);
        char *p = buf;
        while (*p && isspace((unsigned char)*p)) p++;

        /* restore line counter; Numlines set below only on success */
        Lines = old_lines;

        /* cancel on empty or q/Q */
        if (*p == '\0' || ((p[0] == 'q' || p[0] == 'Q') && p[1] == '\0')) {
            Numlines = old_num;
            output(MSG_NUMLNCONF);
            return 0;
        }

        /* 'A'/'a' => auto */
        if ((p[0] == 'a' || p[0] == 'A') && p[1] == '\0') {
            if (rc_set_scalar(Uid, "Numlines", "0") != 0) {
                output(MSG_NUMLNSFAIL);
                Numlines = old_num;
                return -1;
            }
            Numlines = detect_terminal_lines();
            output(MSG_NUMLNSOK, Numlines);
            return 0;
        }

        /* numeric (0 => auto) */
        char *endp = NULL;
        long t = strtol(p, &endp, 10);
        while (endp && *endp && isspace((unsigned char)*endp)) endp++;

        if (endp != p && (!endp || *endp == '\0') && t == 0) {
            if (rc_set_scalar(Uid, "Numlines", "0") != 0) {
                output(MSG_NUMLNSFAIL);
                Numlines = old_num;
                return -1;
            }
            Numlines = detect_terminal_lines();
            output(MSG_NUMLNSOK, Numlines);
            return 0;
        }

        if (endp == p || (endp && *endp) || t < 10 || t > 200) {
            Numlines = old_num;
            output(MSG_NUMLNSERR);
            return 0;  /* don’t kick user out */
        }

        v = (int)t;
        Numlines = v;  /* accept immediately */
    }

    /* persist explicit value to sklaffrc */
    {
        char vstr[16];
        snprintf(vstr, sizeof(vstr), "%d", v);
        if (rc_set_scalar(Uid, "Numlines", vstr) != 0) {
            output(MSG_NUMLNSFAIL);
            return -1;  /* real error: file write */
        }
    }

    output(MSG_NUMLNSOK, v);
    return 0;
}
#if defined(HAVE_FROTZ) && HAVE_FROTZ
static int ensure_dir(const char *path, mode_t mode);
#endif

#define ZGAME_COMMAND_LEN 64
#define ZGAME_TITLE_LEN   160
#define ZGAME_TITLE_COLUMN 38

struct ZGAME_ENTRY {
    char command[ZGAME_COMMAND_LEN];
    char title[ZGAME_TITLE_LEN];
    char filename[NAME_MAX + 1];
};


/*
 * Trim leading and trailing whitespace in-place.
 */
static char *
zgame_trim(char *s)
{
    char *end;

    while (*s && isspace((unsigned char)*s))
        s++;

    end = s + strlen(s);

    while (end > s && isspace((unsigned char)end[-1]))
        *--end = '\0';

    return s;
}


/*
 * Read one entry from ZGAMES_FILE.
 *
 * Format:
 *
 *   command:title:filename
 *
 * The first ':' separates command from title and the last ':'
 * separates title from filename. This allows ':' inside titles.
 *
 * Blank lines and comments beginning with '#' are ignored.
 *
 * Returns 1 for an entry, 0 at EOF.
 */
static int
read_zgame_entry(FILE *fp, struct ZGAME_ENTRY *game)
{
    char line[512];
    char *p;
    char *first;
    char *last;
    char *command;
    char *title;
    char *filename;

    while (fgets(line, sizeof(line), fp) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';

        p = zgame_trim(line);

        if (*p == '\0' || *p == '#')
            continue;

        first = strchr(p, ':');
        last = strrchr(p, ':');

        if (first == NULL || last == NULL || first == last)
            continue;

        *first = '\0';
        *last = '\0';

        command = zgame_trim(p);
        title = zgame_trim(first + 1);
        filename = zgame_trim(last + 1);

        if (*command == '\0' ||
            *title == '\0' ||
            *filename == '\0')
            continue;

        /*
         * Story files must live directly in ZGAME_DIR.
         * Do not allow paths in zgames.
         */
        if (strchr(filename, '/') != NULL ||
            !strcmp(filename, ".") ||
            !strcmp(filename, ".."))
            continue;

        if (strlen(command) >= sizeof(game->command) ||
            strlen(title) >= sizeof(game->title) ||
            strlen(filename) >= sizeof(game->filename))
            continue;

        strlcpy(game->command, command, sizeof(game->command));
        strlcpy(game->title, title, sizeof(game->title));
        strlcpy(game->filename, filename, sizeof(game->filename));

        return 1;
    }

    return 0;
}


/*
 * Build the full path to a story file.
 */
static int
zgame_path(const struct ZGAME_ENTRY *game,
           char *path, size_t pathsz)
{
    int n;

    n = snprintf(path, pathsz, "%s/%s",
                 ZGAME_DIR, game->filename);

    if (n < 0 || (size_t)n >= pathsz)
        return -1;

    return 0;
}


/*
 * Check whether a story file is actually installed and readable.
 *
 * open() is intentional here rather than access(): SklaffKOM runs
 * setuid and access() checks the real uid instead of the effective uid.
 */
static int
zgame_installed(const struct ZGAME_ENTRY *game,
                char *path, size_t pathsz)
{
    struct stat st;
    int fd;

    if (zgame_path(game, path, pathsz) == -1)
        return 0;

    fd = open(path, O_RDONLY);
    if (fd == -1)
        return 0;

    if (fstat(fd, &st) == -1) {
        close(fd);
        return 0;
    }

    close(fd);

    return S_ISREG(st.st_mode);
}


/*
 * Run one Z-machine story through Frotz.
 *
 * This intentionally follows the terminal and signal handling
 * already used successfully by cmd_zork().
 */
static int
run_frotz_game(const char *gamefile)
{
#if !defined(HAVE_FROTZ) || !HAVE_FROTZ
    (void)gamefile;
    output("\n%s\n\n", MSG_ZORK_OFF);
    return 0;
#else

    struct stat st;
    sigset_t sigmask, oldsigmask;
    pid_t pid;
    int status = 0;

    if (ensure_dir(ZGAME_DIR, 0755) == -1) {
        output("%s\n", MSG_FROTZ_GAMEDIR_ERROR);
        return 0;
    }

    if (ensure_dir(FROTZ_DATA_DIR, 0700) == -1) {
        output("%s\n", MSG_FROTZ_DATADIR_ERROR);
        return 0;
    }

    /*
     * SklaffKOM only supports the bundled, SklaffKOM-specific Frotz.
     * Never fall back to a stock frotz from PATH.
     */
    if (stat(FROTZ_BIN, &st) == -1 || !S_ISREG(st.st_mode)) {
        dlog(3, "run_frotz_game: bundled Frotz missing: %s",
             FROTZ_BIN);
        output("%s\n", MSG_FROTZ_NOT_FOUND);
        return 0;
    }

    /*
     * The current SklaffKOM Frotz build uses UTF-8 terminal I/O.
     * Do not prevent other terminal encodings from trying it: ASCII-only
     * games may work fine, but warn that non-ASCII input/output can differ.
     */
    if (!Utf8) {
    LINE answer;

    output("\n%s\n", MSG_FROTZ_UTF8_WARNING);
    output(MSG_FROTZ_CONTINUE);
    fflush(stdout);

    input("", answer, 2, 0, 0, 0);
    output("\n");
}

    {
        char *const argv[] = {
            (char *)FROTZ_BIN,
            "-Z", "0",
            "-R", FROTZ_DATA_DIR,
            (char *)gamefile,
            NULL
        };

        sigemptyset(&sigmask);
        sigaddset(&sigmask, SIGNAL_NEW_TEXT);
        sigaddset(&sigmask, SIGNAL_NEW_MSG);

        sigprocmask(SIG_BLOCK, &sigmask, &oldsigmask);

        signal(SIGNAL_NEW_TEXT, SIG_IGN);
        signal(SIGNAL_NEW_MSG, SIG_IGN);

        set_avail(Uid, 1);

        pid = fork();

        if (pid < 0) {
            perror("fork");
            set_avail(Uid, 0);
            signal(SIGNAL_NEW_TEXT, baffo);
            signal(SIGNAL_NEW_MSG, newmsg);
            sigprocmask(SIG_SETMASK, &oldsigmask, NULL);
            return 0;
        }

        if (pid == 0) {
            sig_reset();
            tty_reset();

            execv(FROTZ_BIN, argv);

            perror("execv");
            _exit(127);
        }

        (void)waitpid(pid, &status, 0);
    }

    signal(SIGNAL_NEW_TEXT, baffo);
    signal(SIGNAL_NEW_MSG, newmsg);
    sigprocmask(SIG_SETMASK, &oldsigmask, NULL);

    tty_raw();
    output("\n");
    set_avail(Uid, 0);

    return 1;
#endif
}

static size_t
zgame_display_len(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    size_t len = 0;

    while (*p) {
        /*
         * Count UTF-8 characters rather than bytes.
         * Continuation bytes begin with binary 10xxxxxx.
         */
        if ((*p & 0xc0) != 0x80)
            len++;

        p++;
    }

    return len;
}


/*
 * Sort the installed-game list by title.  strcasecmp() is sufficient
 * for the mostly ASCII/UTF-8 titles used here and keeps ASCII titles
 * case-insensitive.  Use the command as a stable tie-breaker.
 */
static int
zgame_compare_title(const void *a, const void *b)
{
    const struct ZGAME_ENTRY *ga = a;
    const struct ZGAME_ENTRY *gb = b;
    int r;

    r = strcasecmp(ga->title, gb->title);
    if (r == 0)
        r = strcasecmp(ga->command, gb->command);

    return r;
}


/*
 * Output one row in the adventure table.
 *
 * printf field widths count bytes, not displayed UTF-8 characters,
 * so calculate the padding ourselves.
 */
static void
zgame_output_row(const char *title, const char *command)
{
    size_t len;
    int padding;

    len = zgame_display_len(title);
    padding = ZGAME_TITLE_COLUMN - (int)len;

    if (padding < 2)
        padding = 2;

    output("%s%*s%s\n", title, padding, "", command);
}

/*
 * cmd_adventure - list installed Z-machine games or start one
 *
 * Examples:
 *
 *   Äventyr
 *   Äventyr zork 1
 *   Äventyr stugan
 *
 * A game is available only when it exists both in ZGAMES_FILE
 * and as a regular readable file in ZGAME_DIR.
 */
int
cmd_adventure(char *args)
{
    FILE *fp;
    struct ZGAME_ENTRY game;
    struct ZGAME_ENTRY *games = NULL;
    char query[ZGAME_COMMAND_LEN];
    char gamefile[PATH_MAX];
    char *p;
    size_t count = 0;
    size_t capacity = 0;
    size_t i;

#if !defined(HAVE_FROTZ) || !HAVE_FROTZ
    output("\n%s\n\n", MSG_ZORK_OFF);
    return 0;
#endif

    Change_msg = 1;
    Change_prompt = 1;

    fp = fopen(ZGAMES_FILE, "r");
    if (fp == NULL) {
        dlog(3, "cmd_adventure: cannot open %s: %s",
             ZGAMES_FILE, strerror(errno));
        output("\n%s\n\n", MSG_ADVENTURE_REGISTRY_ERROR);
        return 0;
    }

    if (args == NULL)
        args = "";

    while (*args && isspace((unsigned char)*args))
        args++;

    /*
     * No argument: collect all installed games, sort by title,
     * then display them in the same friendly style as BBSLink.
     */
    if (*args == '\0') {
        while (read_zgame_entry(fp, &game)) {
            struct ZGAME_ENTRY *tmp;
            size_t new_capacity;

            if (!zgame_installed(&game,
                                 gamefile, sizeof(gamefile)))
                continue;

            if (count == capacity) {
                new_capacity = capacity ? capacity * 2 : 16;

                tmp = realloc(games,
                              new_capacity * sizeof(*games));
                if (tmp == NULL) {
                    free(games);
                    fclose(fp);
                    sys_error("cmd_adventure", 1, "realloc");
                    return -1;
                }

                games = tmp;
                capacity = new_capacity;
            }

            games[count++] = game;
        }

        fclose(fp);

        output("\n%s\n\n", MSG_ADVENTURE_INTRO1);
        output("%s\n\n", MSG_ADVENTURE_INTRO2);
        output("%s\n\n", MSG_ADVENTURE_INTRO3);

        if (count == 0) {
            output("%s\n\n", MSG_ADVENTURE_NO_GAMES);
            free(games);
            return 0;
        }

        qsort(games, count, sizeof(*games),
              zgame_compare_title);

        zgame_output_row(MSG_ADVENTURE_TITLE,
                         MSG_ADVENTURE_CODE);
        zgame_output_row(MSG_ADVENTURE_TITLE_RULE,
                         MSG_ADVENTURE_CODE_RULE);

        for (i = 0; i < count; i++)
            zgame_output_row(games[i].title,
                             games[i].command);

        free(games);
        output("\n");
        return 0;
    }

    /*
     * Trim the requested command.
     */
    if (strlen(args) >= sizeof(query)) {
        fclose(fp);
        output("\n%s\n\n", MSG_ADVENTURE_UNKNOWN);
        return 0;
    }

    strlcpy(query, args, sizeof(query));

    p = zgame_trim(query);

    if (p != query)
        memmove(query, p, strlen(p) + 1);

    /*
     * Exact, case-insensitive match against the command field.
     */
    while (read_zgame_entry(fp, &game)) {
        if (strcasecmp(query, game.command) != 0)
            continue;

        fclose(fp);

        if (!zgame_installed(&game,
                             gamefile, sizeof(gamefile))) {
            output("\n" MSG_ADVENTURE_NOT_INSTALLED "\n\n",
                   game.title);
            return 0;
        }

        dlog(6,
             "cmd_adventure: starting [%s] file=[%s]",
             game.command, game.filename);

        return run_frotz_game(gamefile);
    }

    fclose(fp);

    output("\n" MSG_ADVENTURE_UNKNOWN_NAMED "\n\n",
           query);
    return 0;
}

/*
* Implementation of Zork (and possibly other z-code games
* Work in progress, only testing for now
*/
#if defined(HAVE_FROTZ) && HAVE_FROTZ
static int ensure_dir(const char *path, mode_t mode)
{
    struct stat st;
    if (stat(path, &st) == 0) {
        if (S_ISDIR(st.st_mode)) return 0;
        errno = ENOTDIR;
        return -1;
    }
    if (errno != ENOENT) return -1;
    return mkdir(path, mode);
}
#endif

int
cmd_zork(char *args)
{
    char *p = args;
    char adventure_cmd[16];

#if !defined(HAVE_FROTZ) || !HAVE_FROTZ
    output("\n%s\n\n", MSG_ZORK_OFF);
    return 0;
#endif

    Change_msg = 1;
    Change_prompt = 1;

    if (!p)
        p = "";

    while (*p && isspace((unsigned char)*p))
        p++;

    /*
     * No argument: show the traditional Zork help/menu.
     */
    if (*p == '\0') {
        output(MSG_BADARG);
        return 0;
    }

    if (*p != '1' && *p != '2' && *p != '3') {
        output(MSG_NOARG);
        return 0;
    }

    snprintf(adventure_cmd, sizeof(adventure_cmd),
             "zork %c", *p);

    return cmd_adventure(adventure_cmd);
}

/*
 * launch_bbslink_client - run the bundled C client with BBSLink credentials
 *
 * SklaffKOM may be setuid to the sklaff service account. Normalize both
 * real and effective IDs in the *child* before invoking any external helper,
 * so the client can read a private, service-account-owned credentials file.
 * Never use a shell or interpolate a door code into a command string.
 */
#if defined(ENABLE_BBSLINK) && ENABLE_BBSLINK
static int
launch_bbslink_client(const char *door, const char *user_number)
{
    sigset_t sigmask, oldsigmask;
    pid_t pid;
    int status = 0;
    const char *const argv_plain[] = {
        BBSLINK_CLIENT_BIN, door, user_number, NULL
    };
    const char *const argv_utf8[] = {
        CP437_BIN, BBSLINK_CLIENT_BIN, door, user_number, NULL
    };

    sigemptyset(&sigmask);
    sigaddset(&sigmask, SIGNAL_NEW_TEXT);
    sigaddset(&sigmask, SIGNAL_NEW_MSG);
    sigprocmask(SIG_BLOCK, &sigmask, &oldsigmask);
    signal(SIGNAL_NEW_TEXT, SIG_IGN);
    signal(SIGNAL_NEW_MSG, SIG_IGN);
    set_avail(Uid, 1);

    pid = fork();
    if (pid < 0) {
        perror("fork");
    } else if (pid == 0) {
        gid_t egid = getegid();
        uid_t euid = geteuid();
        sig_reset();
        tty_reset();

        /* The BBSLink client explicitly refuses mismatched process IDs. */
        if (setregid(egid, egid) != 0 || setreuid(euid, euid) != 0) {
            perror("bbslink: normalize process credentials");
            _exit(126);
        }

        if (Utf8)
            execv(CP437_BIN, (char *const *)argv_utf8);
        else
            execv(BBSLINK_CLIENT_BIN, (char *const *)argv_plain);
        perror("bbslink: exec");
        _exit(127);
    } else {
        while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
            ;
    }

    signal(SIGNAL_NEW_TEXT, baffo);
    signal(SIGNAL_NEW_MSG, newmsg);
    sigprocmask(SIG_SETMASK, &oldsigmask, NULL);
    tty_raw();
    output("\n");
    set_avail(Uid, 0);
    return pid < 0 ? -1 : 0;
}
#endif

/*
 * cmd_bbslink - show available BBSLink games or start a game
 *
 * The bundled bbslink_client is built by --enable-bbslink.  The game list
 * remains in SklaffKOM; the client performs only network authentication
 * and the Telnet connection.  Incoming FTN/news/mail are unrelated.
 */
int
cmd_bbslink(char *args)
{
    char uid_buf[16];
    char game_code[64];
#if defined(ENABLE_BBSLINK) && ENABLE_BBSLINK
    struct stat client_st;
#endif

    if (!ENABLE_BBSLINK) {
        output("\n" MSG_BBSLINK_OFF "\n\n");
        return 0;
    }

    Change_msg = 1;
    Change_prompt = 1;

    snprintf(uid_buf, sizeof(uid_buf), "%d", Uid);
    if (!args)
        args = "";
    while (*args == ' ')
        args++;

    if (*args == '\0') {
        show_bbslink_games();
        return 0;
    }
    if (!find_bbslink_game(args, game_code, sizeof(game_code))) {
        output("\nOkänt BBSLink-spel: %s\n\n", args);
        return 0;
    }

#if defined(ENABLE_BBSLINK) && ENABLE_BBSLINK
    /* Use stat(), not access(): this BBS can run setuid sklaff. */
    if (stat(BBSLINK_CLIENT_BIN, &client_st) != 0 ||
        !S_ISREG(client_st.st_mode)) {
        output("\n" MSG_BBSLINK_OFF "\n\n");
        return 0;
    }
    return launch_bbslink_client(game_code, uid_buf);
#else
    return 0;
#endif
}
/* 
 * cmd_footnote - allows adding a "footnote" to a text
 * args: textnumber (args)
 * ret: 0 always
 * added on 2025-10-14, PL
 */
int
cmd_footnote(char *args)
{
    char fname[PATH_MAX], tmpfile[PATH_MAX], *buf, *oldbuf, *ptr;
    long textnum;
    struct TEXT_ENTRY te;
    int fd;
    struct TEXT_HEADER th;
    //struct TEXT_BODY *tb;

    dlog(6, "cmd_footnote: enter args=[%s]", (args && *args) ? args : "(empty)");

    /* Do we have args or should we work with the last text read? : */
    if (!args || *args == '\0') {
        if (Last_conf == Current_conf)
            textnum = Last_text;
        else {
            output("\n%s\n\n", MSG_NOTINCONF);
            return 0;
        }
    } else {
        textnum = parse_text(args);
    }

    if (textnum <= 0) {
        output("\n"MSG_USEFOOT "\n\n");
        return 0;
    }

    if (Current_conf <= 0) {
        output("\n"MSG_NOTINMBOX "\n\n");
        return 0;
    }

    struct CONF_ENTRY *ce = get_conf_struct(Current_conf);

    if (!ce || conf_is_external(ce->type)) {
        output("\n" MSG_FOOTINLOCAL "\n\n");
        return 0;
    }

    snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);

    if ((fd = open_file(fname, OPEN_QUIET)) == -1) {
        output("\n"MSG_NOTEXT "\n\n");
        return 0;
    }

    if ((buf = read_file(fd)) == NULL) {
        close_file(fd);
        output("\n"MSG_NOREADFILE "\n\n");
        return 0;
    }
	/* CLOSE THE FD HERE on the success path */
	if (close_file(fd) == -1) {
    /* optional: log but continue; we already have the content in buf */
    dlog(3, "cmd_footnote: close_file failed after read");
	}
	oldbuf = buf;

/* Strip any F:-lines before parsing, so get_text_entry() never chokes */
{
    char *p = oldbuf;
    size_t L = strlen(oldbuf);
    char *san = malloc(L + 1);
    char *w = san;
    if (!san) { sys_error("cmd_fotnot", 1, "malloc"); free(oldbuf); return 0; }

    while (*p) {
        char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);
        /* copy line if it doesn't start with "F:" */
        if (!(len >= 2 && p[0] == 'F' && p[1] == ':')) {
            memcpy(w, p, len);
            w += len;
            if (nl) *w++ = '\n';
        }
        if (!nl) break;
        p = nl + 1;
    }
    *w = '\0';

    buf = get_text_entry(san, &te);
    free(san);
    if (!buf) { /* parsing failed */
        output("\n"MSG_NOPARSEFILE "\n\n");
        free(oldbuf);
        return 0;
    }
}

    if (te.th.author != Uid) {
        output("\n"MSG_FNERROR01 "\n\n");
        free(oldbuf);
        return 0;
    }

/* Kontrollera direkt i filen om F:-rader redan finns */
FILE *checkfp = fopen(fname, "r");
if (checkfp) {
    char lnbuf[LINE_LEN];
    int foundF = 0;
    while (fgets(lnbuf, sizeof(lnbuf), checkfp)) {
        if (strncmp(lnbuf, "F:", 2) == 0) {
            foundF = 1;
            break;
        }
    }
    fclose(checkfp);
    if (foundF) {
        output("\n"MSG_FNERROR02 "\n\n");
        free(oldbuf);
        return 0;
    }

}

    /* Skapa temporärfil för editorn */
    user_dir(Uid, tmpfile);
    strcat(tmpfile, TMP_FOOTNOTE);

    if ((fd = create_file(tmpfile)) == -1) {
        sys_error("cmd_fotnot", 3, "create_file");
        free_text_entry(&te);
        free(oldbuf);
        return 0;
    }
    close_file(fd);

    output("\n->" MSG_FOOTNOTE " %ld\n", textnum);
    output(MSG_FOOTINPUT "\n\n");

    /* Använd line_ed (samma som cmd_mod_note) */
    if (line_ed(tmpfile, &th, 0, 1, 0, NULL, NULL) == 0) {
        unlink(tmpfile);
        output("\n"MSG_CANCELED" \n\n");
        free_text_entry(&te);
        free(oldbuf);
        return 0;
    }

    /* Läs resultatet från editorn */
    if ((fd = open_file(tmpfile, 0)) == -1) {
        output("\n"MSG_NOOPENTMP "\n\n");
        free_text_entry(&te);
        free(oldbuf);
        return 0;
    }
    if ((ptr = read_file(fd)) == NULL) {
        output("\n"MSG_NOREADTMP "\n\n");
        close_file(fd);
        free_text_entry(&te);
        free(oldbuf);
        return 0;
    }
    close_file(fd);
    unlink(tmpfile);

    /* Lägg till fotnot till slutet av textfilen */
FILE *fp = fopen(fname, "a");
if (!fp) {
    output("\n"MSG_NOWRITEFILE "\n\n");
    free(ptr);
    free_text_entry(&te);
    free(oldbuf);
    return 0;
}

/* ensure a blank line before the F: block */
//fprintf(fp, "\n");

///* Prefixa varje rad med F: */
char *p = ptr;
char linebuf[LINE_LEN];
while (*p) {
    char *nl = strchr(p, '\n');
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    if (len >= sizeof(linebuf))
        len = sizeof(linebuf) - 1;
    memcpy(linebuf, p, len);
    linebuf[len] = '\0';

    fprintf(fp, "F:%s\n", linebuf);

    if (!nl)
        break;
    p = nl + 1;
}
fclose(fp);
non_critical();   /* make sure no lock is held */

/* Touch file so modification time updates and caches are refreshed */
struct stat st;
stat(fname, &st);

    output("\n"MSG_FOOTED "\n\n");
	/* Force Sklaffkom to forget cached text pointers */
//	Last_text = 0;
//	Current_text = 0;
    free(ptr);
    free_text_entry(&te);
    free(oldbuf);
/* Brute-force flush: free the global text parser state if any */
//te.body = NULL;
//te.cl = NULL;
//te.th.num = 0;

    return 0;
}

/*
* cmd_like - adds a "like" ("hyllning") to an article
* args: textnumber (args)
* ret: 0 always
* added on 2025-10-18, PL
*/

int
cmd_like(char *args)
{
    char confxtra[PATH_MAX];
    char *buf, *oldbuf;
    char *p, *hiss_start, *hiss_end;
    time_t now = time(NULL);
    int fd;
	struct TEXT_ENTRY te;
	long textnum;

    if (Current_conf <= 0) {
        output("\n"MSG_NOTINMBOX "\n\n");
        return 0;
    }

    struct CONF_ENTRY *ce = get_conf_struct(Current_conf);

    if (!ce || conf_is_external(ce->type)) {
        output("\n" MSG_PRAISELOCAL "\n\n");
        return 0;
    }

    if (*args == '\0') {
        if (!Last_text) {
            output("\n"MSG_NOTXTYET "\n\n");
            return 0;
        }
        textnum = Last_text;
    } else {
        textnum = atol(args);
        if (textnum <= 0) {
            output("\n"MSG_NOTXTVALID "\n\n");
            return 0;
        }
    }


/* Läs in texten och kontrollera att den inte är din egen */
{
    char fname[PATH_MAX];
    snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, Current_conf, textnum);

    if ((fd = open_file(fname, OPEN_QUIET)) == -1) {
        output("\n"MSG_NOTXT "\n\n");
        return 0;
    }

    char *buf = read_file(fd);
    close_file(fd);
    if (!buf) {
        output("\n"MSG_NOREADFILE "\n\n");
        return 0;
    }

    char *ptr = get_text_entry(buf, &te);
    if (!ptr) {
        free(buf);
        output("\n"MSG_NOPARSEFILE "\n\n");
        return 0;
    }

    if (te.th.author == Uid) {
        free(buf);
        output("\n"MSG_PRAISEOWN "\n\n");
        return 0;
    }

    free(buf);
}



    snprintf(confxtra, sizeof(confxtra), "%s/%d%s", SKLAFF_DB, Current_conf, CONFXTRA_FILE);

    if ((fd = open_file(confxtra, OPEN_CREATE)) == -1) {
        output("\n"MSG_OPEN_C_E"\n\n");
        return 0;
    }

    if ((buf = read_file(fd)) == NULL) {
        close_file(fd);
        output("\n"MSG_READ_C_E"\n\n");
        return 0;
    }

    oldbuf = buf;

    // Check for existing ![hiss] block
    hiss_start = strstr(buf, "![hiss]");
    if (hiss_start) {
        hiss_start += strlen("![hiss]");
        while (*hiss_start == '\r' || *hiss_start == '\n') hiss_start++;
        hiss_end = strstr(hiss_start, "![");  // Beginning of next block
        if (!hiss_end) hiss_end = buf + strlen(buf);

        // Check if this user already liked this text
        char match[64];
        snprintf(match, sizeof(match), "%d:%ld:", Uid, textnum);
        p = hiss_start;
        while (p < hiss_end) {
            if (strncmp(p, match, strlen(match)) == 0) {
                output("\n"MSG_1ISENOUGH "\n\n");
                free(oldbuf);
                close_file(fd);
                return 0;
            }
            while (*p && *p != '\n' && p < hiss_end) p++;
            if (*p == '\n') p++;
        }

        // Append new like to existing ![hiss] block
        FILE *fp = fopen(confxtra, "a");
        if (!fp) {
            output("\n"MSG_OPEN_C_E"\n\n");
            free(oldbuf);
            close_file(fd);
            return 0;
        }

        fprintf(fp, "%d:%ld:%ld\n", Uid, textnum, (long)now);
        fclose(fp);
    } else {
        // No ![hiss] block — create it and append entry
        FILE *fp = fopen(confxtra, "a");
        if (!fp) {
            output("\n"MSG_READ_C_E"\n\n");
            free(oldbuf);
            close_file(fd);
            return 0;
        }

        fprintf(fp, "![hiss]\n%d:%ld:%ld\n", Uid, textnum, (long)now);
        fclose(fp);
    }

	output("\n%s%ld%s\n\n", MSG_TEXT, textnum, MSG_PRAISED);
    free(oldbuf);
    close_file(fd);
    return 0;
}

/*
 * cmd_unlike - removes a user's like ("hyllning") from a text
 * args: textnumber (args)
 * ret: 0 always
 * added on 2025-10-17, PL
 */
int
cmd_unlike(char *args)
{
    char confxtra[PATH_MAX];
    char *buf, *oldbuf, *p, *w;
    char match[64];
    long textnum;
    int fd;

    if (Current_conf <= 0) {
        output("\n"MSG_NOTINMBOX"\n\n");
        return 0;
    }

    struct CONF_ENTRY *ce = get_conf_struct(Current_conf);

    if (!ce || conf_is_external(ce->type)) {
        output("\n" MSG_PRAISELOCAL "\n\n");
        return 0;
    }

    if (*args == '\0') {
        if (!Last_text) {
            output("\n"MSG_NOTXTYET"\n\n");
            return 0;
        }
        textnum = Last_text;
    } else {
        textnum = atol(args);
        if (textnum <= 0) {
            output("\n"MSG_NOTXTVALID"\n\n");
            return 0;
        }
    }

    snprintf(confxtra, sizeof(confxtra), "%s/%d%s", SKLAFF_DB, Current_conf, CONFXTRA_FILE);

    if ((fd = open_file(confxtra, OPEN_CREATE)) == -1) {
        output("\nCould not open confxtra, this is bad, contact your SysOp!\n\n");
        return 0;
    }

    if ((buf = read_file(fd)) == NULL) {
        close_file(fd);
        output("\nCould not read confxtra, this is bad, contact your SysOp!\n\n");
        return 0;
    }
    close_file(fd);
    oldbuf = buf;

    snprintf(match, sizeof(match), "%d:%ld:", Uid, textnum);

    // Build new content without the matching line
    size_t L = strlen(buf);
    char *newbuf = malloc(L + 1);
    if (!newbuf) {
        free(oldbuf);
        sys_error("cmd_unlike", 1, "malloc");
        return 0;
    }
    w = newbuf;
    p = buf;
    int found = 0;
    while (*p) {
        char *nl = strchr(p, '\n');
        size_t len = nl ? (size_t)(nl - p) : strlen(p);

        if (!(len >= strlen(match) && strncmp(p, match, strlen(match)) == 0)) {
            memcpy(w, p, len);
            w += len;
            if (nl) *w++ = '\n';
        } else {
            found = 1;
        }
        if (!nl) break;
        p = nl + 1;
    }
    *w = '\0';

    if (!found) {
        output("\n"MSG_NOTPRAISED"\n\n");
        free(oldbuf);
        free(newbuf);
        return 0;
    }

    // Write back updated confxtra
    FILE *fp = fopen(confxtra, "w");
    if (!fp) {
            output("\nCould not write to confxtra, please let your Sysop know!\n\n");
        free(oldbuf);
        free(newbuf);
        return 0;
    }
    fputs(newbuf, fp);
    fclose(fp);

output("\n%s%ld%s\n\n", MSG_YOURPRAISE, textnum, MSG_ISREMOVED);
    free(oldbuf);
    free(newbuf);
    return 0;
}

/*
 * cmd_change_cdesc - change or add a conference description
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */
int
cmd_change_cdesc(char *args)
{
    int c_num;
    LINE confname, desc;
    char *current_desc = NULL;

    if ((args == NULL) || (!strlen(args))) {
        c_num = Current_conf;
        strcpy(args, conf_name(c_num, confname));
    } else {
        args = expand_name(args, CONF, 0, NULL);
        c_num = conf_num(args);
        if (c_num == -1) return 0;
    }

    if (!c_num) {
        output("\n%s\n\n", MSG_NOCHMBOX);
        return 0;
    }

    if (!is_conf_creator(Uid, c_num)) {
        output("\n%s %s.\n\n", MSG_NOTCREATOR, args);
        return 0;
    }

    current_desc = get_conf_description(c_num);
    if (current_desc && *current_desc) {
        output("\n%s\n%s\n", MSG_CURRDESC, current_desc);
        free(current_desc);
    } else {
        output("\n%s\n", MSG_NODESCYET);
    }

    output("\n%s\n> ", MSG_GIVENEWDESC);
    input("", desc, 80, 0, 0, 0);
    rtrim(desc);

    if (*desc == '\0') {
        /* Ta bort beskrivning */
        if (remove_confxtra_section(c_num, "desc") == 0) {
            output("\n"MSG_DESCDEL"\n\n");
        } else {
            output("\n"MSG_DESCERROR01"\n\n");
        }
    } else {
        if (write_confxtra_section(c_num, "desc", desc) == 0) {
            output("\n"MSG_DESCCONFIRM"\n\n");
        } else {
            output("\n"MSG_DESCERROR02"\n\n");
        }
    }

    return 0;
}

#ifdef SWEDISH
static const char *
swedish_month(const char *mon)
{
    if (!strcmp(mon, "Jan")) return "januari";
    if (!strcmp(mon, "Feb")) return "februari";
    if (!strcmp(mon, "Mar")) return "mars";
    if (!strcmp(mon, "Apr")) return "april";
    if (!strcmp(mon, "May")) return "maj";
    if (!strcmp(mon, "Jun")) return "juni";
    if (!strcmp(mon, "Jul")) return "juli";
    if (!strcmp(mon, "Aug")) return "augusti";
    if (!strcmp(mon, "Sep")) return "september";
    if (!strcmp(mon, "Oct")) return "oktober";
    if (!strcmp(mon, "Nov")) return "november";
    if (!strcmp(mon, "Dec")) return "december";

    return mon;
}
#endif

int
cmd_version(char *args)
{
#ifdef SWEDISH

	char mon[4];
	int day, year;
#endif

	const char *build;
    struct utsname uts;

build = strchr(sklaff_version, '(');

if (build && build > sklaff_version && build[-1] != ' ') {
    output("\nSklaffKOM version %.*s %s\n\n",
           (int) (build - sklaff_version),
           sklaff_version,
           build);
} else {
    output("\nSklaffKOM version %s\n\n", sklaff_version);
}
	output(MSG_VERSIONH1"\n"); /* Upphovsrättsrubrik */
    output(MSG_VERSIONH1U"\n\n");
    display_credits();
    output(MSG_VERSIONH2"\n"); /* Licensrubrik */
    output(MSG_VERSIONH2U"\n\n");
    output(MSG_VERSIONL1"\n");
    output(MSG_VERSIONL2"\n\n");
    output(MSG_VERSIONH3"\n"); /* Systemrubrik */
    output(MSG_VERSIONH3U"\n\n");

#ifdef SWEDISH
    if (sscanf(sklaff_build_date, "%3s %d %d",
               mon, &day, &year) == 3) {
        output("%-12s %d %s %d %s\n",
               MSG_COMPILED,
               day,
               swedish_month(mon),
               year,
               sklaff_build_time);
    } else {
        output("%-12s %s %s\n",
               MSG_COMPILED,
               sklaff_build_date,
               sklaff_build_time);
    }
#else
    output("%-12s %s %s\n",
           MSG_COMPILED,
           sklaff_build_date,
           sklaff_build_time);
#endif

    output("%-12s %s\n", MSG_LANGUAGE, MSG_LANGNAME);

    if (uname(&uts) == 0) {
        output("%-12s %s %s\n",
               MSG_PLATFORM,
               uts.sysname,
               uts.machine);
    } else {
        output("%-12s %s\n",
               MSG_PLATFORM,
               MSG_UNKNOWN);
    }

    output("%-12s %s\n",
           MSG_SSYSOP,
           SKLAFF_SYSOP);

    /*
    if (args && (!strcmp(args, "extern") || !strcmp(args, "-v")))
        show_external_versions();
    */

    output("\n");
    return 0;
}

/*
 * cmd_block_user - modify user's personal blocklist
 * args: user arguments (args)
 * ret: ok (0) or error (-1)
 */

int
cmd_block_user(char *args)
{
    int u_num, j;
    char u_name[255];
    struct SKLAFFRC *rc;
    char user_home[255];
    char *ptr, *nbuf;
    struct TEXT_HEADER th;
    int fd;
    char *func_name = "cmd_block_user";

    (void)args;

    u_num = Uid;
    user_name(u_num, u_name);

    rc = read_sklaffrc(u_num);
    if (rc != NULL) {
        (void) user_dir(u_num, user_home);
        strcat(user_home, TMP_NOTE);

        if ((fd = create_file(user_home)) == -1) {
            sys_error(func_name, 3, "open_file (LOCAL_SKLAFFRC)");
            return -1;
        }

        j = strlen(rc->blocklist) + LINE_LEN;
        if ((nbuf = malloc(j)) == NULL) {
            sys_error(func_name, 1, "malloc");
            return -1;
        }

        memset(nbuf, 0, j);
        strcpy(nbuf, rc->blocklist);

        critical();
        write_file(fd, nbuf);
        close_file(fd);
        non_critical();

        output("\n");
        output(MSG_BLOCKINTRO1 "\n");
        output(MSG_BLOCKINTRO2 "\n\n");

        if (line_ed(user_home, &th, 0, 1, 0, NULL, NULL) == 0) {
            unlink(user_home);
            output("\n");
        } else {
            if ((fd = open_file(user_home, 0)) == -1) {
                sys_error(func_name, 4, "open_file");
                return -1;
            }

            if ((ptr = read_file(fd)) == NULL) {
                sys_error(func_name, 3, "read_file");
                close_file(fd);
                return 0;
            }

            close_file(fd);
            unlink(user_home);

            strcpy(rc->blocklist, ptr); /* modified on 2026-06-16, PL */
            free(ptr);
        }

        write_sklaffrc(Uid, rc);

        /*
         * If SklaffKOM keeps the current user's SKLAFFRC in memory elsewhere,
         * reload/update that copy here too. Do not make display_text() read
         * sklaffrc from disk for every displayed text.
         *
         * modified on 2026-06-16, PL
         */
    }

    return 0;
}

/*
 * cmd_change_charset - change terminal character set
 * args: none
 * ret: success (0) or failure (-1)
 */

int
cmd_change_charset(char *args)
{
    if (args && *args) {
        output("\n%s\n\n", MSG_NOARG);
        return 0;
    }

    return select_charset(0);
}

/*
 * cmd_mod_conf - change conference properties
 *
 * Changes:
 *   - conference name
 *   - description
 *   - conference type
 *   - FTN domain/tag for FTN conferences
 *
 * args: conference name, or current conference if empty
 * ret: ok (0) or error (-1)
 */

int
cmd_mod_conf(char *args)
{
    int c_num;
    int existing_num;
    int new_type;
    int ftn_found;
    int desc_changed;
    int ftn_changed;
    int entry_changed;
    int changed;
    char *expanded;
    char *current_desc;
    struct CONF_ENTRY *cep;
    struct CONF_ENTRY ce;
    struct CONF_FTN_CONFIG ftnconf;
    struct CONF_FTN_CONFIG old_ftnconf;
    LINE oldname;
    LINE newname;
    LINE olddesc;
    LINE newdesc;

    /*
     * Resolve conference.
     */
    if (args == NULL || *args == '\0') {
        c_num = Current_conf;
    } else {
        expanded = expand_name(args, CONF, 0, NULL);
        if (expanded == NULL)
            return 0;

        c_num = conf_num(expanded);
        if (c_num < 0)
            return 0;
    }

    if (!c_num) {
        output("\n%s\n\n", MSG_NOCHMBOX);
        return 0;
    }

    /*
     * Keep the same permission rule as the old conference
     * modification commands.
     */
    if (!is_conf_creator(Uid, c_num)) {
        conf_name(c_num, oldname);
        output("\n%s %s.\n\n", MSG_NOTCREATOR, oldname);
        return 0;
    }

    cep = get_conf_struct(c_num);
    if (cep == NULL) {
        output("\n%s\n\n", MSG_CONFMISSING);
        return -1;
    }

    /*
     * get_conf_struct() returns a pointer to static storage.
     * Work on our own copy while asking the questions.
     */
    memcpy(&ce, cep, sizeof(ce));
    strlcpy(oldname, ce.name, sizeof(oldname));

    /*
     * Read current description.
     *
     * get_conf_description() returns the stored line including its
     * line ending.  Remove that before using it as an editable
     * default string for input().
     */
    olddesc[0] = '\0';

    current_desc = get_conf_description(c_num);
    if (current_desc != NULL) {
        strlcpy(olddesc, current_desc, sizeof(olddesc));
        olddesc[strcspn(olddesc, "\r\n")] = '\0';
        free(current_desc);
    }

    output("\n");

    /*
     * Conference name.
     *
     * Same behaviour as cmd_change_cname(): the current value is
     * pre-filled and duplicate conference names are rejected.
     */
    output("%s", MSG_NEWNAME);
    input(oldname, newname, LINE_LEN, 0, 0, 0);
    ltrim(newname);

    if (*newname == '\0') {
        output("\n%s\n\n", MSG_NOCHNAME);
        return 0;
    }

    existing_num = conf_num(newname);

    if (existing_num > 0 && existing_num != c_num) {
        output("\n%s\n\n", MSG_ERRCNAME);
        return 0;
    }

    /*
     * Description.
     *
     * The current description is pre-filled.  Clearing the entire
     * line removes the description.
     */
    output("%s", MSG_MODCONF_DESC);
    input(olddesc, newdesc, 80, 0, 0, 0);
    rtrim(newdesc);

    /*
     * Conference type.
     */
    new_type = prompt_conf_type(ce.type);

    /*
     * FTN configuration is only asked for when the resulting
     * conference type is FTN.
     *
     * Existing ftnconf is loaded and used as the editable default.
     * If no ftnconf exists, start with the standard values.
     *
     * Dormant ftnconf files are deliberately kept when changing
     * a conference away from FTN.
     */
    ftn_found = 0;
    ftn_changed = 0;

    if (conf_is_ftn(new_type)) {
        if (conf_load_ftnconf(c_num, &ftnconf, &ftn_found) != 0) {
            output("\n%s\n\n", MSG_MODCONF_BADFTN);
            return 0;
        }

        if (ftn_found) {
            old_ftnconf = ftnconf;
        } else {
            conf_init_ftnconf(&ftnconf);
        }

        if (prompt_ftnconf(&ftnconf) != 0)
            return -1;

        /*
         * A previously missing ftnconf is itself a change, even if
         * the user accepts all newly entered/default values.
         */
        if (!ftn_found) {
            ftn_changed = 1;
        } else if (
            old_ftnconf.version != ftnconf.version ||
            strcmp(old_ftnconf.type, ftnconf.type) != 0 ||
            strcmp(old_ftnconf.domain, ftnconf.domain) != 0 ||
            strcmp(old_ftnconf.tag, ftnconf.tag) != 0) {
            ftn_changed = 1;
        }
    }

    /*
     * Determine what actually changed before writing anything.
     */
    desc_changed = (strcmp(olddesc, newdesc) != 0);

    entry_changed =
        strcmp(oldname, newname) != 0 ||
        ce.type != new_type;

    changed =
        entry_changed ||
        desc_changed ||
        ftn_changed;

    if (!changed) {
        output("\n%s\n\n", MSG_MODCONF_NOCHANGE);
        return 0;
    }

    /*
     * Update our in-memory conference entry.
     *
     * Do NOT silently change ce.life here.  Conference lifetime is
     * an independent stored property and is outside the scope of
     * "Ändra möte".
     */
    strlcpy(ce.name, newname, sizeof(ce.name));
    ce.type = new_type;

    /*
     * Only rewrite ftnconf when its contents actually changed.
     */
    if (conf_is_ftn(new_type) && ftn_changed) {
        if (conf_write_ftnconf(c_num, &ftnconf) != 0) {
            dlog(2,
                "cmd_mod_conf: could not write ftnconf for conference %d",
                c_num);
            return -1;
        }
    }

    /*
     * Update description only if it actually changed.
     */
    if (desc_changed) {
        if (*newdesc == '\0') {
            /*
             * Only remove the section if a description existed before.
             */
            if (*olddesc != '\0') {
                if (remove_confxtra_section(c_num, "desc") != 0) {
                    output("\n" MSG_DESCERROR01 "\n\n");
                    return -1;
                }
            }
        } else {
            if (write_confxtra_section(c_num, "desc", newdesc) != 0) {
                output("\n" MSG_DESCERROR02 "\n\n");
                return -1;
            }
        }
    }

    /*
     * Only rewrite CONF_FILE if name or conference type changed.
     */
    if (entry_changed) {
        if (conf_store_entry(&ce) != 0) {
            output("\n%s\n\n", MSG_CONFMISSING);
            return -1;
        }
    }

    output("\n%s\n\n", MSG_MODCONF_SAVED);

    return 0;
}

int
cmd_wall(char *args)
{
    if (args && *args) {
        output("\n%s\n\n", MSG_NOARG);
        return 0;
    }


    if (!ENABLE_IBOL || IBOL_LOGOUT_COUNT <= 0) {
        output("\n%s\n\n", MSG_IBOL_DISABLED);
        return 0;
    }

    if (display_ibol_entries(IBOL_LOGOUT_COUNT) >= 0)
        (void)prompt_ibol_oneliner();

    return 0;
}
