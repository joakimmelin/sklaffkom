/* conf.c */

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
#include <errno.h>
#include <unistd.h>
#include <limits.h>

#include "sklaff.h"
#include "ext_globals.h"




/* ReadMap is private to conf.c – tracks user's read totals per conference */
struct ReadMap {
    int num;               /* 0 == mailbox */
    long read_total;       /* sum of (to-from+1) from CONFS_FILE */
    int is_member;         /* 1 if present in user's CONFS_FILE */
    struct ReadMap *next;
};

/* Local helpers for ReadMap lookups */
/* modified on 2025-10-02, PL */
static long
read_total_for(struct ReadMap *rmap, int num)
{
    while (rmap) {
        if (rmap->num == num) return rmap->read_total;
        rmap = rmap->next;
    }
    return 0;
}

static int
is_member_for(struct ReadMap *rmap, int num)
{
    while (rmap) {
        if (rmap->num == num) return rmap->is_member;
        rmap = rmap->next;
    }
    return 0;
}   



void free_userlist(struct USER_LIST *);

/*
 * conf_name - finds out name of conference
 * args: conference number (num), pointer to string (name)
 * ret: pointer to string or NULL
 */

char *
conf_name(int num, char *name)
{
    int fd;
    char *buf, *oldbuf;
    struct CONF_ENTRY ce;

    if (num == 0) {
        strcpy(name, MSG_MAILBOX);
        return name;
    }
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        sys_error("conf_name", 1, "open_file");
        return NULL;
    }
    if ((buf = read_file(fd)) == NULL) {
        sys_error("conf_name", 2, "read_file");
        return NULL;
    }
    oldbuf = buf;
    if (close_file(fd) == -1) {
        sys_error("conf_name", 3, "close_file");
        return NULL;
    }
    buf = get_conf_entry(buf, &ce);
    while ((ce.num != num) && buf)
        buf = get_conf_entry(buf, &ce);
    free(oldbuf);
    if (ce.num == num) {
        strcpy(name, ce.name);
        return name;
    } else
        return NULL;
}

/*
 * conf_num - get number of conference
 * args: name of conference (name)
 * ret: number of conference or failure (0) or error (-1)
 */

int
conf_num(char *name)
{
    int fd;
    char *buf, *oldbuf;
    struct CONF_ENTRY ce;
    LINE mboxname;

    if (name == NULL)
        return -1;
    strcpy(mboxname, MSG_MAILBOX);
    if (cmp_strings(mboxname, name))
        return 0;
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        sys_error("conf_name", 1, "open_file");
        return 0;
    }
    if ((buf = read_file(fd)) == NULL) {
        sys_error("conf_name", 2, "read_file");
        return 0;
    }
    oldbuf = buf;
    if (close_file(fd) == -1) {
        sys_error("conf_name", 3, "close_file");
        return 0;
    }
    buf = get_conf_entry(buf, &ce);
    while (buf && (strcmp(name, ce.name) != 0))
        buf = get_conf_entry(buf, &ce);
    free(oldbuf);
    if (strcmp(name, ce.name) == 0)
        return ce.num;
    else
        return -1;
}

/*
 * get_conf_struct - get conference entry struct
 * args: conference (num)
 * ret: pointer to static CONF_ENTRY or NULL
 */

struct CONF_ENTRY *
get_conf_struct(int num)
{
    int fd;
    char *buf, *oldbuf;
    static struct CONF_ENTRY ce;

    if (!num) {
    }
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        sys_error("get_conf_struct", 1, "open_file");
        return NULL;
    }
    if ((buf = read_file(fd)) == NULL) {
        sys_error("get_conf_struct", 2, "read_file");
        return NULL;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        sys_error("get_conf_struct", 3, "close_file");
        return NULL;
    }
    buf = get_conf_entry(buf, &ce);
    while ((ce.num != num) && buf)
        buf = get_conf_entry(buf, &ce);
    free(oldbuf);
    if (ce.num == num)
        return &ce;
    else
        return NULL;
}

/*
 * get_confrc_struct - get confrc struct for conference
 * args: conference (num)
 * ret: pointer to static USER_LIST or NULL
 */

struct USER_LIST *
get_confrc_struct(int num)
{
    int fd;
    char *buf, *oldbuf;
    LONG_LINE file_name;
    struct USER_LIST *ul;

    if (num <= 0) {
        return NULL;
    }
    snprintf(file_name, sizeof(file_name), "%s/%d%s", SKLAFF_DB, num, CONFRC_FILE);
    if ((fd = open_file(file_name, 0)) == -1) {
        sys_error("get_confrc_struct", 1, "open_file");
        return NULL;
    }
    fflush(stdout);
    if ((buf = read_file(fd)) == NULL) {
        sys_error("get_confrc_struct", 2, "read_file");
        return NULL;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        sys_error("get_confrc_struct", 3, "close_file");
        return NULL;
    }
    ul = get_confrc_users(buf);
    free(oldbuf);
    return ul;
}

/*
 * is_conf_creator - check if user if creator of conference
 * args: user (u_num), conference (c_num)
 * ret: yes (1) or no (0)
 */

int
is_conf_creator(int u_num, int c_num)
{
    struct CONF_ENTRY *ce;

    if (!c_num)
        return 1;
    if ((ce = get_conf_struct(c_num)) == NULL) {
        return 0;
    }
    return (u_num == ce->creator);
}

/*
 * can_see_conf - is user allowed to see conference?
 * args: user (u_num), conference (c_num), type (t_num) creator (cr_num)
 * ret: yes (1) or no (0)
 */

int
can_see_conf(int u_num, int c_num, int t_num, int cr_num)
{
    int right;
    int access;
    struct USER_LIST *ul;

    access = conf_access_type(t_num);
    if (access < 0)
        return 0;

    if (access != SECRET_CONF)
        return 1;
    if (cr_num == u_num)
        return 1;
    if (member_of(u_num, c_num)) {
        return 1;
    }
    ul = get_confrc_struct(c_num);
    right = conf_right(ul, u_num, t_num, cr_num);
    free_userlist(ul);
    return ((right < 2) && (right >= 0));
}


/*
 * stringify_confs_struct - make string from confs struct
 * args: pointer to CONFS_ENTRY
 * ret: pointer to static string
 */

char *
stringify_confs_struct(struct CONFS_ENTRY * cse, char *buf)
{
    LINE intbuf;
    struct INT_LIST *int_list_sav;

    sprintf(buf, "%d:", cse->num);
    int_list_sav = cse->il;
    while (cse->il) {
        sprintf(intbuf, "%ld-%ld", cse->il->from, cse->il->to);
        strcat(buf, intbuf);
        cse->il = cse->il->next;
        if (cse->il)
            strcat(buf, ",");
    }
    strcat(buf, "\n");
    cse->il = int_list_sav;
    return buf;
}

/*
 * conf_init_ftnconf - initialize a conference FTN configuration
 */

void
conf_init_ftnconf(struct CONF_FTN_CONFIG *fc)
{
    if (fc == NULL)
        return;

    memset(fc, 0, sizeof(*fc));

    fc->version = 1;
    strlcpy(fc->type, "echomail", sizeof(fc->type));
}


/*
 * conf_load_ftnconf - read a conference ftnconf file
 *
 * ret:
 *   0  success, including when no ftnconf exists
 *  -1  malformed file or read error
 *
 * *found is set to 1 when a valid ftnconf was found.
 */

int
conf_load_ftnconf(int confnum, struct CONF_FTN_CONFIG *fc, int *found)
{
    FILE *fp;
    char path[PATH_MAX];
    char line[1024];
    char section[32];
    char *end;
    char *ep;
    long version;
    int seen_version;
    int seen_type;
    int seen_domain;
    int seen_tag;

    if (confnum <= 0 || fc == NULL || found == NULL)
        return -1;

    conf_init_ftnconf(fc);

    *found = 0;
    section[0] = '\0';

    seen_version = 0;
    seen_type = 0;
    seen_domain = 0;
    seen_tag = 0;

    if (snprintf(path, sizeof(path), "%s/%d/ftnconf",
            SKLAFF_DB, confnum) >= (int)sizeof(path)) {
        dlog(3, "conf_load_ftnconf: path too long for conference %d",
            confnum);
        return -1;
    }

    fp = fopen(path, "r");
    if (fp == NULL) {
        if (errno == ENOENT)
            return 0;

        dlog(3, "conf_load_ftnconf: could not open conference %d ftnconf: %s",
    confnum, strerror(errno));
        return -1;
    }

    while (fgets(line, sizeof(line), fp) != NULL) {
    /*
     * Remove CR/LF explicitly before parsing section headers.
     * rtrim() is not responsible for stripping line endings.
     */
    line[strcspn(line, "\r\n")] = '\0';

    ltrim(line);
    rtrim(line);
    
        if (line[0] == '\0' || line[0] == '#')
            continue;

        /*
         * Section header:
         *
         * ![version]
         * ![type]
         * ![domain]
         * ![tag]
         */
        if (line[0] == '!' && line[1] == '[') {
            end = strchr(line + 2, ']');

            if (end == NULL || end[1] != '\0') {
                dlog(3,
                    "conf_load_ftnconf: malformed section header in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            *end = '\0';

            if (strlen(line + 2) >= sizeof(section)) {
                dlog(3,
                    "conf_load_ftnconf: section name too long in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            strlcpy(section, line + 2, sizeof(section));
            continue;
        }

        if (section[0] == '\0') {
            dlog(3,
                "conf_load_ftnconf: value outside section in conference %d",
                confnum);
            fclose(fp);
            return -1;
        }

        if (strcasecmp(section, "version") == 0) {
            if (seen_version) {
                dlog(3,
                    "conf_load_ftnconf: duplicate version in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            errno = 0;
            ep = NULL;
            version = strtol(line, &ep, 10);

            if (errno != 0 || ep == line || *ep != '\0' ||
                version < 0 || version > INT_MAX) {
                dlog(3,
                    "conf_load_ftnconf: invalid version in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            fc->version = (int)version;
            seen_version = 1;

        } else if (strcasecmp(section, "type") == 0) {
            if (seen_type) {
                dlog(3,
                    "conf_load_ftnconf: duplicate type in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            strlcpy(fc->type, line, sizeof(fc->type));
            seen_type = 1;

        } else if (strcasecmp(section, "domain") == 0) {
            if (seen_domain) {
                dlog(3,
                    "conf_load_ftnconf: duplicate domain in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            strlcpy(fc->domain, line, sizeof(fc->domain));
            seen_domain = 1;

        } else if (strcasecmp(section, "tag") == 0) {
            if (seen_tag) {
                dlog(3,
                    "conf_load_ftnconf: duplicate tag in conference %d",
                    confnum);
                fclose(fp);
                return -1;
            }

            strlcpy(fc->tag, line, sizeof(fc->tag));
            seen_tag = 1;

        } else {
            dlog(3,
                "conf_load_ftnconf: unknown section [%.31s] in conference %d",
                section, confnum);
            fclose(fp);
            return -1;
        }

        section[0] = '\0';
    }

    if (ferror(fp)) {
        dlog(3,
            "conf_load_ftnconf: error while reading conference %d ftnconf",
            confnum);
    fclose(fp);
        return -1;
    }

    fclose(fp);

    if (!seen_version || !seen_type ||
        !seen_domain || !seen_tag) {
        dlog(3,
            "conf_load_ftnconf: incomplete configuration in conference %d",
            confnum);
        return -1;
    }

    if (fc->version != 1) {
        dlog(3,
            "conf_load_ftnconf: unsupported type [%.31s] in conference %d",
            fc->type, confnum);
        return -1;
    }

    if (strcasecmp(fc->type, "echomail") != 0) {
        dlog(3,
            "conf_load_ftnconf: domain or tag missing in conference %d",
            confnum);
        return -1;
    }

    if (fc->domain[0] == '\0' || fc->tag[0] == '\0') {
        dlog(3,
            "conf_load_ftnconf: domain or tag missing in conference %d",
            confnum);
        return -1;
    }

    *found = 1;
    return 0;
}

/*
 * conf_write_ftnconf - write a conference ftnconf atomically
 */

int
conf_write_ftnconf(int confnum, const struct CONF_FTN_CONFIG *fc)
{
    char path[PATH_MAX];
    char tmppath[PATH_MAX];
    LONG_LINE data;
    size_t len;
    size_t off;
    ssize_t written;
    int fd;

    if (confnum <= 0 || fc == NULL)
        return -1;

    if (fc->version != 1 ||
        strcasecmp(fc->type, "echomail") != 0 ||
        fc->domain[0] == '\0' ||
        fc->tag[0] == '\0') {
        return -1;
    }

    /*
     * Do not allow values to create additional ftnconf lines.
     */
    if (strpbrk(fc->domain, "\r\n") != NULL ||
        strpbrk(fc->tag, "\r\n") != NULL)
        return -1;

    if (snprintf(path, sizeof(path), "%s/%d/ftnconf",
            SKLAFF_DB, confnum) >= (int)sizeof(path))
        return -1;

    if (snprintf(tmppath, sizeof(tmppath), "%s.tmp.%ld",
            path, (long)getpid()) >= (int)sizeof(tmppath))
        return -1;

    if (snprintf(data, sizeof(data),
            "![version]\n"
            "%d\n"
            "![type]\n"
            "%s\n"
            "![domain]\n"
            "%s\n"
            "![tag]\n"
            "%s\n",
            fc->version,
            fc->type,
            fc->domain,
            fc->tag) >= (int)sizeof(data))
        return -1;

    critical();

    fd = create_file(tmppath);
    if (fd == -1) {
        non_critical();
        return -1;
    }

    len = strlen(data);
    off = 0;

    while (off < len) {
        written = write(fd, data + off, len - off);

        if (written < 0) {
            if (errno == EINTR)
                continue;

            close_file(fd);
            unlink(tmppath);
            non_critical();
            return -1;
        }

        if (written == 0) {
            close_file(fd);
            unlink(tmppath);
            non_critical();
            return -1;
        }

        off += (size_t)written;
    }

    if (close_file(fd) == -1) {
        unlink(tmppath);
        non_critical();
        return -1;
    }

    if (rename(tmppath, path) == -1) {
        unlink(tmppath);
        non_critical();
        return -1;
    }

    non_critical();

    return 0;
}

/*
 * free_confs_entry - free malloc memory in CONFS_ENTRY
 * args: pointer to CONFS_ENTRY
 */

void
free_confs_entry(struct CONFS_ENTRY * cse)
{
    struct INT_LIST *til, *wil;

    wil = cse->il;
    while (wil) {
        til = wil->next;
        free(wil);
        wil = til;
    }
    cse->il = NULL;
    return;
}

/*
 * free_userlist - free malloc memory in USER_LIST
 * args: pointer to USER_LIST
 */

void
free_userlist(struct USER_LIST * ul)
{
    struct USER_LIST
    *tul;

    while (ul) {
        tul = ul->next;
        free(ul);
        ul = tul;
    }
}

/*
 * replace_confs - replace CONFS_ENTRY in confsfile
 * args: pointer to CONFS_ENTRY (cse), buffer to replace in (buf)
 * ret: pointer to buffer with replaced entry
 */

char *
replace_confs(struct CONFS_ENTRY * cse, char *buf)
{
    char *tbuf, *nbuf, *obuf, temp;
    HUGE_LINE tmpbuf;
    int i;
    struct CONFS_ENTRY tcse;

    obuf = buf;
    i = strlen(buf) + LINE_LEN;
    nbuf = (char *) malloc(i);  /* Jaja... */
    memset(nbuf, 0, i);

    /* Find confs-entry */

    while (buf) {
        buf = get_confs_entry(buf, &tcse);
        if (cse->num == tcse.num)
            break;
        free_confs_entry(&tcse);
    }

    if (cse->num == tcse.num) {

        /* Scan until beginning of confs-entry in buf */

        tbuf = buf;

        if (tbuf > obuf)
            tbuf--;

        while ((tbuf > obuf) && (*tbuf == '\n'))
            tbuf--;

        while ((tbuf > obuf) && (*tbuf != '\n'))
            tbuf--;

        if (tbuf > obuf)
            tbuf++;

        temp = *tbuf;
        *tbuf = '\0';           /* Set 'length' of obuf */

        strcpy(nbuf, obuf);
        *tbuf = temp;
        strcat(nbuf, stringify_confs_struct(cse, tmpbuf));
        strcat(nbuf, buf);
        free(obuf);
        free_confs_entry(&tcse);
    }
    return nbuf;
}

/*
 * replace_conf - replace CONF_ENTRY in conffile
 * args: pointer to CONF_ENTRY (ce), buffer to replace in (buf)
 * ret: pointer to a newly allocated buffer with the replaced entry (caller must free), or NULL on failure
 */

/* Major rewrite by PL August 2025 due to inconsisent behaviour in usenet meetings */
char *
replace_conf(struct CONF_ENTRY *ce, char *buf)
{
    char *tbuf, *nbuf, *obuf;
    int i;
    LONG_LINE newline;
    struct CONF_ENTRY tce = {0};   /* Temporary entry for comparison */

    if (!ce || !buf)
        return NULL;  /* Invalid input */

    obuf = buf;  /* Save original pointer */

    /* Allocate a new buffer large enough to hold replacement */
    i = strlen(buf) + LINE_LEN;
    nbuf = (char *) malloc(i);
    if (!nbuf)
        return NULL;  /* Allocation failed */

    memset(nbuf, 0, i);

    /* Search for the conf entry to replace */
    while (buf) {
        char *prev_buf = buf;
        buf = get_conf_entry(buf, &tce);
        if (buf && ce->num == tce.num)
            break;
        if (!buf) {
            /* Reached end without match */
            free(nbuf);
            return NULL;
        }
        if (buf == prev_buf) {
            /* Prevent infinite loop if get_conf_entry is buggy */
            break;
        }
    }

    /* At this point, buf points to the conf entry to be replaced */
    tbuf = buf;
    if (!tbuf) {
        free(nbuf);
        return NULL;
    }

    /* Backtrack to find start of line for the matching entry */
    if (tbuf > obuf)
        tbuf--;

    while ((tbuf > obuf) && (*tbuf == '\n'))
        tbuf--;

    while ((tbuf > obuf) && (*tbuf != '\n'))
        tbuf--;

    if (tbuf > obuf)
        tbuf++;  /* Now tbuf points to start of the line to replace */

    /* Terminate original buffer just before the matching line */
    *tbuf = '\0';

    /* Create the new replacement line */
    snprintf(newline, sizeof(newline), "%d:%ld:%d:%lld:%d:%d:%d:%s\n",
             ce->num, ce->last_text, ce->creator, (long long) ce->time,
             ce->type, ce->life, ce->comconf, ce->name);

    /* Assemble the new buffer */
    strcpy(nbuf, obuf);        /* Keep content before the replaced line */
    strcat(nbuf, newline);     /* Add new entry */
    strcat(nbuf, buf);         /* Add remaining content after replaced line */

    /* DO NOT free(obuf) here — caller owns original memory */

    return nbuf;
}

/*
 * conf_store_entry - replace one conference entry in CONF_FILE
 * args: conference entry to write
 * ret: ok (0) or error (-1)
 */

int
conf_store_entry(struct CONF_ENTRY *ce)
{
    int fd;
    int rc;
    char *buf;
    char *newbuf;

    if (ce == NULL)
        return -1;

    if ((fd = open_file(CONF_FILE, 0)) == -1)
        return -1;

    if ((buf = read_file(fd)) == NULL) {
        close_file(fd);
        return -1;
    }

    newbuf = replace_conf(ce, buf);
    if (newbuf == NULL) {
        free(buf);
        close_file(fd);
        return -1;
    }

    critical();

    /*
     * Important: write_file() frees newbuf itself on success.
     */
    rc = write_file(fd, newbuf);

    if (rc != 0) {
        /*
         * write_file() does not free the buffer on failure.
         */
        free(newbuf);
        free(buf);
        close_file(fd);
        non_critical();
        return -1;
    }

    if (close_file(fd) == -1) {
        free(buf);
        non_critical();
        return -1;
    }

    non_critical();

    /*
     * replace_conf() does not free the original read buffer.
     */
    free(buf);

    return 0;
}

/*
 * stringify_conf_struct - make string from CONF_ENTRY
 * args: pointer to CONF_ENTRY
 * ret: pointer to static string
 */

char *
stringify_conf_struct(struct CONF_ENTRY * conf_entry, char *buf)
{
    sprintf(buf, "%d:%ld:%d:%lld:%d:%d:%d:%s\n", conf_entry->num,
        conf_entry->last_text, conf_entry->creator,
        (long long) conf_entry->time, conf_entry->type, conf_entry->life,
        conf_entry->comconf, conf_entry->name);
    return buf;
}

/*
 * set_conf - set active conference
 * args: conference to set active (conf)
 * ret: conference number
 */

int
set_conf(int conf)
{
    Current_conf = conf;
    Last_conf = conf;
    return conf;
}

/*
 * set_first_conf - set active conference at login
 * ret: conference number
 */

int
set_first_conf(void)
{
    int conf;
    
    /*
    * Optional NiKom-style login:
    * always stop in the Mailbox, even when it contains no unread mail.
    */
    if (Start_mailbox) {
        set_conf(0);
        return 0;
    }

    /*
     * Original SklaffKOM behaviour:
     * start in the Mailbox if it contains unread mail, otherwise
     * continue to the first conference containing unread articles.
     */    
    conf = 0;
    set_conf(conf);
    if (!more_text()) {
        conf = more_conf();
        if (conf != -1) {
            set_conf(conf);
        } else {
            conf = 0;
        }
    }
    return conf;
}

/* Little helper to make list conf show correct number of articles in conferences */
static long
count_existing_texts(int confnum, int uid, long last_text)
{
    long ftext;

    if (last_text <= 0)
        return 0;

    ftext = first_text(confnum, uid);

    if (ftext <= 0 || ftext > last_text)
        return 0;

    return last_text - ftext + 1;
}
int
list_confs(int uid, int all)
{
    int fd;
    char *buf, *oldbuf, *mbuf, *oldmbuf;
    LINE confsname, mboxname;
    struct CONF_ENTRY ce;
    struct CONFS_ENTRY cse;

    /* per-user read/membership map from CONFS_FILE (already have helpers) */
    struct ReadMap *rmap = NULL;

    /* rows to print */
    struct CEL {
        char name[LINE_LEN];
        long total;
        long unreads;
        int  num;
        int  type;
        int  is_member;
        struct CEL *next;
	} *local = NULL, *ftn = NULL, *usenet = NULL, *tail = NULL; /* modified on 2026-06-18, PL */
    /* -------- Build rmap from user's CONFS_FILE (once) -------- */
    user_dir(uid, confsname);
    strcat(confsname, CONFS_FILE);
    if ((fd = open_file(confsname, 0)) == -1) return -1;
    if ((mbuf = read_file(fd)) == NULL) return -1;
    oldmbuf = mbuf;
    if (close_file(fd) == -1) return -1;

    while ((mbuf = get_confs_entry(mbuf, &cse))) {
        struct ReadMap *n = (struct ReadMap *)malloc(sizeof(*n));
        if (!n) { free_confs_entry(&cse); free(oldmbuf); return -1; }

        long sum = 0;
        for (struct INT_LIST *p = cse.il; p; p = p->next)
            sum += (long)(p->to - p->from + 1);

        n->num        = cse.num;        /* 0 == mailbox */
        n->read_total = sum;
        n->is_member  = 1;
        n->next       = rmap;
        rmap = n;

        free_confs_entry(&cse);
    }

    /* -------- Header -------- */
    output("\n");
    output_ansi_fmt(
        "%s\n"
        "%s\n",
        "%s\n"
        "%s\n",
        MSG_CONFH1,
        MSG_CONFH1U
    );

 /* -------- Mailbox first -------- */
mbox_dir(uid, mboxname);
strcat(mboxname, MAILBOX_FILE);
if ((fd = open_file(mboxname, 0)) == -1) { /* cleanup… */ return -1; }
if ((buf = read_file(fd)) == NULL) { close_file(fd); /* cleanup… */ return -1; }
oldbuf = buf;

if ((buf = get_conf_entry(buf, &ce))) {
    long total      = (long)ce.last_text;   /* Mailbox: avoid first_text(0, uid), which may call next_text #1. PL 2026-05-16 */
    long read_total = read_total_for(rmap, 0);
    long unreads    = clamp_nonneg((long)ce.last_text - read_total);
    const char *mark = " ";                 /* keep column alignment */

    if (unreads > total)
        unreads = total;

    output_ansi_fmt(
        CYAN"%6ld  %6ld"DOT"  %s" BR_YELLOW "%s\n" DOT,
        "%6ld  %6ld  %s%s\n",
        total, unreads, mark, ce.name
    );
}free(oldbuf);
(void)close_file(fd);

    /* -------- Read global CONF_FILE and prepare rows -------- */
    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        while (rmap) { struct ReadMap *t = rmap->next; free(rmap); rmap = t; }
        free(oldmbuf);
        return -1;
    }
    if ((buf = read_file(fd)) == NULL) {
        close_file(fd);
        while (rmap) { struct ReadMap *t = rmap->next; free(rmap); rmap = t; }
        free(oldmbuf);
        return -1;
    }
    oldbuf = buf;
    if (close_file(fd) == -1) {
        while (rmap) { struct ReadMap *t = rmap->next; free(rmap); rmap = t; }
        free(oldmbuf); free(oldbuf);
        return -1;
    }

    while ((buf = get_conf_entry(buf, &ce))) {
        if (ce.creator == -1) continue;   /* erased */
        if (ce.num == 0)    continue;     /* mailbox already printed */

        /* Visibility is determined by access class, not transport. */
        int rights = conf_access_type(ce.type);
        if (rights < 0)
            continue;
        if (ce.creator == Uid) rights = OPEN_CONF;
        else if (rights == SECRET_CONF &&
                 !can_see_conf(Uid, ce.num, ce.type, ce.creator))
            continue;

        long total = count_existing_texts(ce.num, uid, (long)ce.last_text); /* Show actual number of existing texts, not highest text number. PL 2026-05-16 */
        long rt    = read_total_for(rmap, ce.num);
        long ur    = clamp_nonneg((long)ce.last_text - rt);

        if (ur > total)
            ur = total;

        struct CEL *n = (struct CEL *)malloc(sizeof(*n));
        if (!n) { free(oldbuf); free(oldmbuf);
                  while (rmap){struct ReadMap *t=rmap->next; free(rmap); rmap=t;}
                  return -1; }

        strlcpy(n->name, ce.name, sizeof(n->name)); /* modified on 2026-06-08, PL */
        n->total     = total;
        n->unreads   = ur;
        n->num       = ce.num;
        n->type      = ce.type;
        n->is_member = is_member_for(rmap, ce.num);
            if (!n->is_member) {
            ur = 0;                 /* unread doesn't matter if not a member */
            }
        n->unreads   = ur;
        n->next      = NULL;		
		if (conf_is_ftn(ce.type)) {
    /*
     * Group FTN conferences after local conferences, sorted alphabetically.
     *
     * modified on 2026-06-18, PL
     */
    		if (!ftn || strcasecmp(n->name, ftn->name) < 0) {
        		n->next = ftn;
        		ftn = n;
    		} else {
        		struct CEL *p = ftn;

        		while (p->next && strcasecmp(n->name, p->next->name) > 0)
            	p = p->next;

        		n->next = p->next;
        		p->next = n;
    		}
		} else if (conf_is_news(ce.type)) {
    	/*
     	* Group Usenet conferences last, sorted alphabetically.
     	*
     	* modified on 2026-06-18, PL
     	*/
    		if (!usenet || strcasecmp(n->name, usenet->name) < 0) {
        		n->next = usenet;
        		usenet = n;
    		} else {
        		struct CEL *p = usenet;

        		while (p->next && strcasecmp(n->name, p->next->name) > 0)
            	p = p->next;

        		n->next = p->next;
        		p->next = n;
    		}
		} else {
    	/*
     	* Keep local conferences in original order.
     	*
     	* modified on 2026-06-18, PL
     	*/
    		if (!local) {
        		local = n;
        		tail = n;
    		} else {
        		tail->next = n;
        		tail = n;
    		}
		}
    }
    free(oldbuf);
    free(oldmbuf);

    /* Only color '*' if ANSI output is enabled */
    /* -------- Print locals then Usenet -------- */
    for (struct CEL *c = local; c; c = c->next) {
        const char *mark = c->is_member ? " " : (Ansi_output ? YELLOW "*" DOT : "*");
        char filelist[PATH_MAX];
        const char *file_suffix = "";
        const char *type_suffix = "";

        snprintf(filelist, sizeof(filelist), "%s/%d%s", FILE_DB, c->num, INDEX_FILE);
        if (file_exists(filelist) != -1)
            file_suffix = " (F)";

        /* modified on 2026-06-08, PL */
        if (conf_is_ftn(c->type))
            type_suffix = " (FTN)";

        output_ansi_fmt(
            CYAN"%6ld  %6ld"DOT"  %s" BR_YELLOW "%s" BLUE"%s" DOT "%s\n",
            "%6ld  %6ld  %s%s%s%s\n",
            c->total, c->unreads, mark, c->name, type_suffix, file_suffix
        );
    }
	/* -------- Print FTN (with colored "(FTN)" suffix) -------- */
	for (struct CEL *c = ftn; c; c = c->next) {
	    const char *mark = c->is_member ? " " : (Ansi_output ? YELLOW "*" DOT : "*");
	    char filelist[PATH_MAX];
	    const char *file_suffix = "";

	    snprintf(filelist, sizeof(filelist), "%s/%d%s", FILE_DB, c->num, INDEX_FILE);
	    if (file_exists(filelist) != -1)
	        file_suffix = " (F)";

	    output_ansi_fmt(
	        CYAN"%6ld  %6ld"DOT"  %s" BR_YELLOW "%s" BLUE" (FTN)" DOT "%s\n",
	        "%6ld  %6ld  %s%s (FTN)%s\n",
	        c->total, c->unreads, mark, c->name, file_suffix
	    );
	}




    /* -------- Print Usenet (with colored "(Usenet)" suffix) -------- */
    for (struct CEL *c = usenet; c; c = c->next) {
        const char *mark = c->is_member ? " " : (Ansi_output ? YELLOW "*" DOT : "*");
    /* Siffror: CYAN, namn: BR_YELLOW, suffix: BLUE */
        output_ansi_fmt(
        CYAN"%6ld  %6ld"DOT"  %s" BR_YELLOW "%s" BLUE" (Usenet)\n" DOT,
        "%6ld  %6ld  %s%s (Usenet)\n",
        c->total, c->unreads, mark, c->name
    );
    }

    output("\n");

    /* cleanup rmap */
    while (rmap) { struct ReadMap *t = rmap->next; free(rmap); rmap = t; }
    /* free CEL lists to keep valgrind happy */
    while (local) { struct CEL *t = local->next; free(local); local = t; }
    while (ftn) { struct CEL *t = ftn->next; free(ftn); ftn = t; } /* modified on 2026-06-18, PL */
    while (usenet){ struct CEL *t = usenet->next; free(usenet); usenet = t; }

    return 0;
}


/*
 * conf_right - checks rights for user in conference
 * args: USER_LIST (ul), user (uid), type (type), creator (cr_num)
 * ret: all (0) or look (1) or none (2) or error (-1)
 */

int
conf_right(struct USER_LIST * ul, int uid, int type, int cr_num)
{
    int xit;
    int access;

    access = conf_access_type(type);
    if (access < 0)
        return -1;

    xit = access;

    if (cr_num == uid) {
        xit = 0;
    } else {
        while (ul) {
            if (ul->num == uid)
                break;
            else
                ul = ul->next;
        }

        if (ul && (ul->num == uid)) {
            /*
             * For open conferences, confrc is a deny list.
             * For closed/secret conferences, confrc is an allow list.
             */
            if (access == OPEN_CONF)
                xit = 1;
            else
                xit = 0;
        }
    }

    return xit;
}

/*
 * num_unread - returns number of unread texts in conference
 * args: user (uid), conference (conf), last text in conference (last)
 * ret: number of texts or error (-1L)
 */

long
num_unread(int uid, int conf, long last)
{
    long unread;
    int fd;
    char *buf, *oldbuf;
    LINE confsname;
    struct CONFS_ENTRY cse;
    struct INT_LIST *int_list_sav;

    user_dir(uid, confsname);
    strcat(confsname, CONFS_FILE);

    if ((fd = open_file(confsname, 0)) == -1) {
        sys_error("num_unread", 1, "open_file");
        return -1L;
    }
    if ((buf = read_file(fd)) == NULL) {
        sys_error("num_unread", 2, "read_file");
        return -1L;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        sys_error("num_unread", 3, "close_file");
        return -1L;
    }
    unread = 0;

    while ((buf = get_confs_entry(buf, &cse))) {
        if (cse.num == conf)
            break;
        free_confs_entry(&cse);
    }

    if (cse.num == conf) {
        unread = last;
        int_list_sav = cse.il;
        while (cse.il) {
            unread = unread - (cse.il->to - cse.il->from + 1L);
            cse.il = cse.il->next;
        }
        cse.il = int_list_sav;
    }
    free_confs_entry(&cse);
    free(oldbuf);
    return unread;
}

/*
 * member_of - check if user is member of conference
 * args: user (uid), conference (conf)
 * ret: yes (1) or no (0) or error (-1)
 */

int
member_of(int uid, int conf)
{
    int fd, xit;
    char *buf, *oldbuf;
    struct CONFS_ENTRY cse;
    LINE confsname;

    user_dir(uid, confsname);
    strcat(confsname, CONFS_FILE);

    if ((fd = open_file(confsname, 0)) == -1) {
        return -1L;
    }
    if ((buf = read_file(fd)) == NULL) {
        return -1L;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        return -1L;
    }
    xit = 0;
    while ((buf = get_confs_entry(buf, &cse)) != NULL) {
        free_confs_entry(&cse);
        if (cse.num == conf) {
            xit = 1;
            break;
        }
    }
    free(oldbuf);
    return xit;
}

/*
 * more_conf - check for conference with unread texts (fast version)
 * ret: conference number or -1
 */

int
more_conf(void)
{
    int fd, fd2, saveconf, i, flag, confnum;
    long text, first = 0, high, *confsiz;
    char *buf, *oldbuf, *buf2, *oldbuf2, *nbuf, *tmpbuf, saved;
    char fname[512];
    struct CONFS_ENTRY cse;
    struct CONF_ENTRY ce, mbox;


    flag = 0;
    high = 0L;

    /* get mailbox */

    strcpy(fname, Mbox);
    strcat(fname, MAILBOX_FILE);
    if ((fd = open_file(fname, 0)) == -1)
        return -1;
    if ((buf = read_file(fd)) == NULL)
        return -1;
    oldbuf = buf;
    if (close_file(fd) == -1)
        return -1;
    buf = get_conf_entry(buf, &mbox);
    free(oldbuf);

    /* get conference list */

    if ((fd = open_file(CONF_FILE, 0)) == -1)
        return -1;
    if ((buf = read_file(fd)) == NULL)
        return -1;
    oldbuf = buf;
    if (close_file(fd) == -1)
        return -1;

    /* get user conference list */

    strcpy(fname, Home);
    strcat(fname, CONFS_FILE);
    if ((fd2 = open_file(fname, 0)) == -1)
        return -1;
    if ((buf2 = read_file(fd2)) == NULL)
        return -1;
    oldbuf2 = buf2;
    if (close_file(fd2) == -1)
        return -1;


    /* check in mailbox */

    buf2 = get_confs_entry(buf2, &cse);
    if (cse.il == NULL)
        text = 1L;
    else if (cse.il->from > 1L)
        text = 1L;
    else
        text = (cse.il->to + 1L);
    if (text > mbox.last_text)
        text = 0L;
    free_confs_entry(&cse);
    if (text > 0) {
        free(oldbuf);
        free(oldbuf2);
        return 0;
    }
    /* check current number of conferences */
    buf = oldbuf;
    ce.num = 0;

    for (;;) {
        confnum = ce.num;
        buf = get_conf_entry(buf, &ce);
        if (buf == NULL)
            break;
    }
    confsiz = malloc(sizeof(*confsiz) * (confnum + 1));
    buf = oldbuf;
    for (;;) {
        buf = get_conf_entry(buf, &ce);
        if (buf == NULL)
            break;
        confsiz[ce.num] = ce.last_text;
    }


    /* check in conferences ahead */

    buf2 = oldbuf2;
    while ((buf2 = get_confs_entry(buf2, &cse))) {
        free_confs_entry(&cse);
        if (cse.num == Current_conf)
            break;
    }

    while ((buf2 = get_confs_entry(buf2, &cse))) {
        saveconf = cse.num;
        while (1) {
            if (cse.il == NULL) {
                text = 1L;
                high = text;
            } else if (cse.il->from > 1L) {
                text = 1L;
                high = 0L;
            } else {
                text = (cse.il->to + 1L);
                if (cse.il->next)
                    high = 0L;
                else
                    high = text;
            }
            free_confs_entry(&cse);
            if (text > confsiz[cse.num]) {
                text = 0L;
                break;
            } else {
                /* buf = oldbuf;
                 * 
                 * while (buf = get_conf_entry(buf, &ce)) if (ce.num == cse.num)
                 * break;
                 * 
                 * sprintf(fname, "%s/%d/%ld", SKLAFF_DB, ce.num, text); */
                sprintf(fname, "%s/%d/%ld", SKLAFF_DB, cse.num, text);
                if (file_exists(fname) == -1) {
                    if (!flag && high) {
                        flag = 1;
                        first = first_text(cse.num, Uid);
                        /* first = first_text(ce.num, Uid); */
                    }
                    if (high && (first > text)) {
                        i = strlen(oldbuf2) + 10;
                        nbuf = (char *) malloc(i);
                        if (!nbuf) {
                            return -1;
                        }
                        memset(nbuf, 0, i);
                        tmpbuf = buf2;
                        tmpbuf--;
                        while ((tmpbuf > oldbuf2) && (*tmpbuf == '\n'))
                            tmpbuf--;
                        while ((tmpbuf > oldbuf2) && (*tmpbuf != '\n'))
                            tmpbuf--;
                        if (tmpbuf > oldbuf2)
                            tmpbuf++;
                        saved = *tmpbuf;
                        *tmpbuf = 0;
                        strcpy(nbuf, oldbuf2);
                        *tmpbuf = saved;
                        snprintf(fname, sizeof(fname), "%d:1-%ld\n", cse.num, (first - 1L));
                        strcat(nbuf, fname);
                        strcat(nbuf, buf2);
                        strcpy(fname, Home);
                        strcat(fname, CONFS_FILE);
                        critical();
                        if ((fd2 = open_file(fname, 0)) == -1)
                            return -1;
                        if (write_file(fd2, nbuf) == -1)
                            return -1;
                        if (close_file(fd2) == -1)
                            return -1;
                        non_critical();
                        high = 0L;
                    } else
                        mark_as_read(text, cse.num);
                    /* mark_as_read(text, ce.num); */
                    free(oldbuf2);
                    strcpy(fname, Home);
                    strcat(fname, CONFS_FILE);
                    if ((fd2 = open_file(fname, 0)) == -1)
                        return -1;
                    if ((buf2 = read_file(fd2)) == NULL)
                        return -1;
                    oldbuf2 = buf2;
                    if (close_file(fd2) == -1)
                        return -1;
					
					while ((buf2 = get_confs_entry(buf2, &cse))) {
						if (cse.num == saveconf)
						break;
						free_confs_entry(&cse);
					}
					
					/*
					 * We just rewrote the user's conference read interval because
					 * the beginning of this conference has expired or missing text
					 * files. Restart this conference using the refreshed entry,
					 * otherwise more_conf() may keep probing the same missing text
					 * forever.
					 *
					 * modified on 2026-06-13, PL
					 */
					continue;
                } else {
                    free(oldbuf2);
                    free(oldbuf);
                    free(confsiz);
                    return saveconf;
                }
            }
        }
    }

    /* check in conferences behind */

    buf2 = oldbuf2;
    buf2 = get_confs_entry(buf2, &cse); /* bypass mailbox */
    free_confs_entry(&cse);

    while ((buf2 = get_confs_entry(buf2, &cse))) {
        if (cse.num == Current_conf) {
            free_confs_entry(&cse);
            break;
        }
        saveconf = cse.num;
        while (1) {
            if (cse.il == NULL) {
                text = 1L;
                high = text;
            } else if (cse.il->from > 1L) {
                text = 1L;
                high = 0L;
            } else {
                text = (cse.il->to + 1L);
                if (cse.il->next)
                    high = 0L;
                else
                    high = text;
            }
            free_confs_entry(&cse);
            if (text > confsiz[cse.num]) {
                text = 0L;
                break;
            } else {
                /*
                buf = oldbuf;
                while (buf = get_conf_entry(buf, &ce))
                  if (ce.num == cse.num) break;
                		sprintf(fname, "%s/%d/%ld", SKLAFF_DB, ce.num, text); */
                sprintf(fname, "%s/%d/%ld", SKLAFF_DB, cse.num, text);
                if (file_exists(fname) == -1) {
                    if (!flag && high) {
                        flag = 1;
                        /* first = first_text(ce.num, Uid); */
                        first = first_text(cse.num, Uid);
                    }
                    if (high && (first > text)) {
                        i = strlen(oldbuf2) + 10;
                        nbuf = (char *) malloc(i);
                        if (!nbuf) {
                            return -1;
                        }
                        memset(nbuf, 0, i);
                        tmpbuf = buf2;
                        tmpbuf--;
                        while ((tmpbuf > oldbuf2) && (*tmpbuf == '\n'))
                            tmpbuf--;
                        while ((tmpbuf > oldbuf2) && (*tmpbuf != '\n'))
                            tmpbuf--;
                        if (tmpbuf > oldbuf2)
                            tmpbuf++;
                        saved = *tmpbuf;
                        *tmpbuf = 0;
                        strcpy(nbuf, oldbuf2);
                        *tmpbuf = saved;
                        sprintf(fname, "%d:1-%ld\n", cse.num, (first - 1L));
                        strcat(nbuf, fname);
                        strcat(nbuf, buf2);
                        strcpy(fname, Home);
                        strcat(fname, CONFS_FILE);
                        critical();
                        if ((fd2 = open_file(fname, 0)) == -1)
                            return -1;
                        if (write_file(fd2, nbuf) == -1)
                            return -1;
                        if (close_file(fd2) == -1)
                            return -1;
                        non_critical();
                        high = 0L;
                    }
                    /* else mark_as_read(text, ce.num); */
                    else
                        mark_as_read(text, cse.num);
                    free(oldbuf2);
                    strcpy(fname, Home);
                    strcat(fname, CONFS_FILE);
                    if ((fd2 = open_file(fname, 0)) == -1)
                        return -1;
                    if ((buf2 = read_file(fd2)) == NULL)
                        return -1;
                    oldbuf2 = buf2;
                    if (close_file(fd2) == -1)
                        return -1;
                    
					while ((buf2 = get_confs_entry(buf2, &cse))) {
						if (cse.num == saveconf)
							break;
						free_confs_entry(&cse);
					}
						
						/*
						* We just rewrote the user's conference read interval because
						* the beginning of this conference has expired or missing text
						* files. Restart this conference using the refreshed entry,
						* otherwise more_conf() may keep probing the same missing text
						* forever.
						*
						* modified on 2026-06-13, PL
						*/
						continue;

                } else {
                    free(oldbuf2);
                    free(oldbuf);
                    free(confsiz);
                    return saveconf;
                }
            }
        }
    }

    /* nothing found */

    free(oldbuf);
    free(oldbuf2);
    free(confsiz);
    return -1;
}

/*
 * last_text - returns last text in conference
 * args: conference (conf), user (uid)
 * ret: textnumber or error (-1)
 */

long
last_text(int conf, int uid)
{
    int fd;
    char *buf, *oldbuf;
    LINE mboxname;
    struct CONF_ENTRY ce;

    if (conf == 0) {

        /*
         *	Mailbox
         */

        mbox_dir(uid, mboxname);
        strcat(mboxname, MAILBOX_FILE);

        if ((fd = open_file(mboxname, 0)) == -1) {
            sys_error("next_text", 1, "open_file");
            return -1L;
        }
        if ((buf = read_file(fd)) == NULL) {
            sys_error("next_text", 2, "read_file");
            return -1L;
        }
        oldbuf = buf;

        if (close_file(fd) == -1) {
            sys_error("next_text", 3, "close_file");
            return -1L;
        }
        if ((buf = get_conf_entry(buf, &ce))) {
            free(oldbuf);
            return ce.last_text;
        }
    }
    /*
     *	Conferences
     */

    if ((fd = open_file(CONF_FILE, 0)) == -1) {
        sys_error("next_text", 1, "open_file");
        return -1L;
    }
    if ((buf = read_file(fd)) == NULL) {
        sys_error("next_text", 2, "read_file");
        return -1L;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        sys_error("next_text", 3, "close_file");
        return -1L;
    }
    while ((buf = get_conf_entry(buf, &ce))) {
        if (ce.num == conf) {
            free(oldbuf);
            return ce.last_text;
        }
    }
    return -1;
}

/*
 * first_text - find first text in conference
 * args: conference (conf)
 * ret: textnumber
 */

long
first_text(int conf, int uid)
{
    LONG_LINE fname;
    LINE fhome;
    long first, last, ptr;

    if (!conf)
        mbox_dir(uid, fhome);
    last = last_text(conf, uid);
    first = 1L;
    ptr = 1L;
    while (last > first) {
        ptr = (first + last) / 2L;
        if (conf) {
            snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, conf, ptr);
        } else {
            snprintf(fname, sizeof(fname), "%s/%ld", fhome, ptr);
        }
        if (file_exists(fname) == -1) {
            if (conf) {
                snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, conf, (ptr - 1L));
            } else {
                snprintf(fname, sizeof(fname), "%s/%ld", fhome, (ptr - 1L));
            }
            if (file_exists(fname) == -1) {
                if (conf) {
                    snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, conf, (ptr - 2L));
                } else {
                    snprintf(fname, sizeof(fname), "%s/%ld", fhome, (ptr - 2L));
                }
                if (file_exists(fname) == -1) {
                    if (conf) {
                        snprintf(fname, sizeof(fname), "%s/%d/%ld", SKLAFF_DB, conf,
                            (ptr - 3L));
                    } else {
                        snprintf(fname, sizeof(fname), "%s/%ld", fhome, (ptr - 3L));
                    }
                    if (file_exists(fname) == -1) {
                        first = (ptr + 1L);
                        ptr = first;
                    } else {
                        last = (ptr - 3L);
                        ptr = last;
                    }
                } else {
                    last = (ptr - 2L);
                    ptr = last;
                }
            } else {
                last = (ptr - 1L);
                ptr = last;
            }
        } else {
            last = ptr;
        }
    }
    return ptr;
}

/*
 * force_unsubscribe - force people to unsubscribe at logintime
 * ret: ok (0) or error (-1)
 */

int
force_unsubscribe(void)
{
    int fd, rights;
    char *buf, *oldbuf;
    LINE confsname, confname;
    struct CONFS_ENTRY ce;
    struct CONF_ENTRY *allconfs;
    struct INT_LIST *intlist;
    struct USER_LIST *ul;

    strcpy(confsname, Home);
    strcat(confsname, CONFS_FILE);

    if ((fd = open_file(confsname, 0)) == -1) {
        return -1L;
    }
    if ((buf = read_file(fd)) == NULL) {
        return -1L;
    }
    oldbuf = buf;

    if (close_file(fd) == -1) {
        return -1L;
    }
    allconfs = get_all_confs();

    while ((buf = get_confs_entry(buf, &ce))) {
        while (ce.il) {
            intlist = ce.il;
            ce.il = ce.il->next;
            free(intlist);
        }
        if (ce.num) {
            ul = get_confrc_struct(ce.num);
            rights = conf_right(ul, Uid,
                allconfs[ce.num].type,
                allconfs[ce.num].creator);
            free_userlist(ul);
            if (rights != 0) {
                conf_name(ce.num, confname);
                cmd_unsubscribe(confname);
            }
        }
    }
    free(oldbuf);
    free(allconfs);
    return 0;
}

/*
 * sort_conf - sort conference list
 * args: conference list (ce_list), number of conferences (count)
 * ret: pointer to CEN struct
 */

struct CEN *
sort_conf(struct CEL * ce_list, int count)
{
    int x;
    struct CEL *saved;
    struct CEN *namelist, *topname;

    if (!ce_list) {
        return NULL;
    }
    namelist = (struct CEN *) malloc((count * sizeof(struct CEN)) + 1);
    if (namelist == NULL) {
        sys_error("sort_conf", 1, "malloc");
        return NULL;
    }
    topname = namelist;
    for (x = 0; x < count; x++) {
        namelist->unreads = ce_list->unreads;
        namelist->creator = ce_list->creator;
        namelist->num = ce_list->num;
        namelist->type = ce_list->type;
        strcpy(namelist->name, ce_list->name);
        fake_string(namelist->name);
        saved = ce_list;
        ce_list = ce_list->next;
        free(saved);
        namelist++;
    }
    qsort(topname, count, sizeof(struct CEN), (int (*) ()) strcmp);
    namelist = topname;
    for (x = 0; x < count; x++) {
        real_string(namelist->name);
        namelist++;
    }
    return topname;
}


/*
 * get_all_confs - read in all confs at once into memory
 * args: none
 * ret:	allconfs (pointer to array)
 */

struct CONF_ENTRY *
get_all_confs(void)
{
    int fd, confnum;
    char *buf, *oldbuf;
    struct CONF_ENTRY ce, *allconfs;

    /* get conference list */

    if ((fd = open_file(CONF_FILE, 0)) == -1)
        return NULL;
    if ((buf = read_file(fd)) == NULL)
        return NULL;
    oldbuf = buf;
    if (close_file(fd) == -1)
        return NULL;

    buf = oldbuf;
    ce.num = 0;

    for (;;) {
        confnum = ce.num;
        buf = get_conf_entry(buf, &ce);
        if (buf == NULL)
            break;
    }
    allconfs = (struct CONF_ENTRY *) malloc(sizeof(struct CONF_ENTRY) * (confnum + 1));
    buf = oldbuf;
    for (;;) {
        buf = get_conf_entry(buf, &ce);
        if (buf == NULL)
            break;
        memcpy(&(allconfs[ce.num]), &ce, sizeof(struct CONF_ENTRY));
        /* output("%d %ld %d %d %s\n", allconfs[ce.num].num,
         * allconfs[ce.num].last_text, allconfs[ce.num].type,
         * allconfs[ce.num].creator, allconfs[ce.num].name); */
    }

    free(oldbuf);

    return allconfs;
}

/*
 * list_news - list new texts for user
 * args: user (uid)
 * ret:	ok (0) or error (-1)
 */

int
list_news(int uid)
{
    int fd, fd2, xit;
    long unreads, left;
    char *buf, *oldbuf, *buf2, *oldbuf2;
    LONG_LINE confsname, mboxname;
    struct CONFS_ENTRY cse;
    struct CONF_ENTRY ce, mbox, *allconfs;
    struct INT_LIST *int_list_sav;

    xit = 0;
    unreads = 0L;
    user_dir(uid, confsname);
    strcat(confsname, CONFS_FILE);

    /* get mailbox */

    mbox_dir(uid, mboxname);
    strcat(mboxname, MAILBOX_FILE);
    if ((fd = open_file(mboxname, 0)) == -1)
        return -1;
    if ((buf = read_file(fd)) == NULL)
        return -1;
    oldbuf = buf;
    if (close_file(fd) == -1)
        return -1;
    buf = get_conf_entry(buf, &mbox);
    free(oldbuf);

    /* get user conference list */

    if ((fd2 = open_file(confsname, 0)) == -1)
        return -1;
    if ((buf2 = read_file(fd2)) == NULL)
        return -1;
    oldbuf2 = buf2;
    if (close_file(fd2) == -1)
        return -1;

    /* pre-read all confs into memory */

    allconfs = get_all_confs();

    output("\n");
    while ((buf2 = get_confs_entry(buf2, &cse)) && !xit) {
        if (!cse.num) {
            ce.num = mbox.num;
            ce.last_text = mbox.last_text;
            ce.type = mbox.type;
            ce.creator = mbox.creator;
            strcpy(ce.name, mbox.name);
        } else {
            memcpy(&ce, &(allconfs[cse.num]), sizeof(struct CONF_ENTRY));
        }
        left = ce.last_text;
        int_list_sav = cse.il;
        while (cse.il) {
            left = left - (cse.il->to - cse.il->from + 1L);
            cse.il = cse.il->next;
        }
        cse.il = int_list_sav;
        if (left != 0L) {
            if (can_see_conf(Uid, ce.num, ce.type, ce.creator)) {
                unreads += left;
                if (output_ansi_fmt(CYAN"%7ld"DOT  BR_YELLOW" %s\n"DOT, "%7ld   %s\n", left, ce.name) == -1) {
                    xit = 1;
                }
            }
        }
        free_confs_entry(&cse);

    }


    if (!unreads) {
        output("%s\n\n", MSG_TOTNULL);
    } else if (unreads == 1) {
        output("\n%s\n\n", MSG_TOTONE);
    } else {
        output_ansi_fmt("\n%s "CYAN"%ld"DOT" %s\n\n","\n%s %ld %s\n\n", MSG_TOTAL, unreads, MSG_UNREADTEXTS);
    }
    free(allconfs);
    free(oldbuf2);
    return 0;
}
