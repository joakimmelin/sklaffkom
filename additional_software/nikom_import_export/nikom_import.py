#!/usr/bin/env python3
"""Append-only importer for NiKomExport files into SklaffKOM."""

import argparse
import base64
import bisect
import datetime
import fcntl
import grp
import os
import pwd
import re
import shutil
import subprocess
import tempfile
import time
import unicodedata
import zlib

SKLAFF_SHELL = "/usr/local/bin/sklaffkom"


def b64(value):
    if isinstance(value, str):
        value = value.encode("ascii")
    return base64.b64decode(value)


def clean_name(value):
    return value.rstrip(b"\x00\r\n")


SF7_FROM_LATIN1 = str.maketrans({
    "å": "}", "ä": "{", "ö": "|",
    "Å": "]", "Ä": "[", "Ö": "\\",
})
SF7_TO_UNICODE = str.maketrans({
    "}": "å", "{": "ä", "|": "ö",
    "]": "Å", "[": "Ä", "\\": "Ö",
})


def source_text(value):
    """Convert NiKom Latin-1 text to Sklaffkom's default SF7 bytes."""
    value = clean_name(value)
    try:
        text = value.decode("utf-8")
    except UnicodeDecodeError:
        text = value.decode("latin-1")
    return text.translate(SF7_FROM_LATIN1).encode("latin-1")


def sf7_unicode(value):
    """Decode Sklaffkom SF7 bytes for Linux interfaces that require UTF-8."""
    return clean_name(value).decode("latin-1").translate(SF7_TO_UNICODE)


def post_subject(value):
    return source_text(value).replace(b"\x00", b"").replace(b"\r", b" ").replace(b"\n", b" ")


def post_body(value):
    body = source_text(value).replace(b"\x00", b"")
    if body and not body.endswith(b"\n"):
        body += b"\n"
    return body, body.count(b"\n")


def decode_unread_state(value):
    raw = zlib.decompress(b64(value))
    if len(raw) != 4 + 4096 + 2048 * 4:
        raise ValueError("invalid exported unread state")
    start = int.from_bytes(raw[:4], "big", signed=True)
    bitmap = raw[4:4100]
    lowest = [int.from_bytes(raw[offset:offset + 4], "big", signed=True)
              for offset in range(4100, len(raw), 4)]
    return start, bitmap, lowest


def post_was_read(state, conf, number):
    start, bitmap, lowest = state
    if number < max(start, lowest[conf]):
        return True
    if number >= start + 32768:
        return False
    index = number % 32768
    return not (bitmap[index // 8] & (1 << (7 - index % 8)))


def merge_read_numbers(path, conf, numbers, dry_run):
    numbers = sorted(set(number for number in numbers if number > 0))
    if not numbers:
        return
    output, found = [], False
    for raw in split_lines(path):
        prefix, separator, value = raw.rstrip(b"\r\n").partition(b":")
        try:
            line_conf = int(prefix)
        except ValueError:
            output.append(raw)
            continue
        if line_conf != conf:
            output.append(raw)
            continue
        found = True
        ranges = []
        for item in value.split(b","):
            if not item:
                continue
            first, last = (int(part) for part in item.split(b"-", 1))
            ranges.append((first, last))
        ranges.extend((number, number) for number in numbers)
        ranges.sort()
        merged = []
        for first, last in ranges:
            if merged and first <= merged[-1][1] + 1:
                merged[-1] = (merged[-1][0], max(merged[-1][1], last))
            else:
                merged.append((first, last))
        output.append(str(conf).encode() + b":" + b",".join(
            str(first).encode() + b"-" + str(last).encode()
            for first, last in merged) + b"\n")
    if found and not dry_run:
        atomic_replace(path, b"".join(output))


def split_lines(path):
    try:
        with open(path, "rb") as f:
            return f.read().splitlines(True)
    except FileNotFoundError:
        return []


def atomic_replace(path, data):
    directory = os.path.dirname(path) or "."
    fd, tmp = tempfile.mkstemp(prefix=".nikom-import-", dir=directory)
    try:
        with os.fdopen(fd, "wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.replace(tmp, path)
    finally:
        try:
            os.unlink(tmp)
        except FileNotFoundError:
            pass


def append_new(path, data):
    fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o600)
    try:
        os.write(fd, data)
        os.fsync(fd)
    finally:
        os.close(fd)


def ensure_dir(path):
    os.makedirs(path, mode=0o700, exist_ok=True)


def read_users(path):
    result = {}
    max_id = 0
    for raw in split_lines(path):
        line = raw.rstrip(b"\r\n")
        parts = line.split(b":", 2)
        if len(parts) != 3:
            continue
        try:
            uid = int(parts[0])
        except ValueError:
            continue
        result[linux_username(source_text(parts[2]))] = uid
        max_id = max(max_id, uid)
    return result, max_id


def linux_username(full_name):
    text = sf7_unicode(full_name)
    fields = text.split()
    if len(fields) >= 2:
        login = fields[0] + fields[-1]
    else:
        login = fields[0].lower() if fields else text
    login = "".join(char for char in unicodedata.normalize("NFKD", login)
                    if not unicodedata.combining(char))
    login = login.encode("ascii", "ignore").decode("ascii").lower()
    if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_.-]*", login):
        raise RuntimeError("cannot derive a valid Linux username from " + repr(full_name))
    return login


def linux_display_name(full_name):
    """Return the imported name shown in Linux account listings."""
    return sf7_unicode(full_name)


def system_account(username):
    """Return the passwd entry for username, or None when it is absent."""
    try:
        return pwd.getpwnam(username)
    except KeyError:
        wanted = username.casefold()
        for account in pwd.getpwall():
            if account.pw_name.casefold() == wanted:
                return account
        return None


def imported_linux_usernames(input_path):
    usernames = set()
    with open(input_path, "rb") as source:
        if source.readline().rstrip(b"\r\n") != b"NIKOM-MIGRATION-1":
            raise SystemExit("unsupported migration file")
        for raw in source:
            fields = raw.rstrip(b"\r\n").split(b"|")
            if len(fields) > 3 and fields[0] == b"U":
                usernames.add(linux_username(source_text(b64(fields[3]))))
    return usernames


def exported_users(input_path):
    result = []
    with open(input_path, "rb") as source:
        if source.readline().rstrip(b"\r\n") != b"NIKOM-MIGRATION-1":
            raise SystemExit("unsupported migration file")
        for raw in source:
            fields = raw.rstrip(b"\r\n").split(b"|")
            if fields and fields[0] == b"U" and len(fields) > 4:
                result.append((int(fields[1]), source_text(b64(fields[3])), clean_name(b64(fields[4]))))
    return result


def letter_timestamp(value):
    text = " ".join(sf7_unicode(value).split())
    if text.startswith("00 00 ") or text in ("000000 00:00",):
        return 0
    for date_format in ("%y%m%d %H:%M", "%d %b %y %H:%M:%S", "%d %b %y %H:%M"):
        try:
            parsed = datetime.datetime.strptime(text, date_format)
            break
        except ValueError:
            parsed = None
    if parsed is None:
        return 0
    return int(time.mktime(parsed.timetuple()))


def cleanup_linux_accounts(usernames, report, dry_run):
    """Remove imported Linux accounts, home directories, and private groups."""
    if os.geteuid() != 0:
        raise RuntimeError("removing Sklaffkom Linux accounts requires root")

    accounts = [account for account in pwd.getpwall()
                if account.pw_shell == SKLAFF_SHELL and account.pw_name in usernames]
    group_names = {account.pw_name for account in accounts}
    for account in accounts:
        try:
            group_names.add(grp.getgrgid(account.pw_gid).gr_name)
        except KeyError:
            pass

    userdel = shutil.which("userdel") or "/usr/sbin/userdel"
    groupdel = shutil.which("groupdel") or "/usr/sbin/groupdel"
    for account in accounts:
        if dry_run:
            report.append(f"would remove Linux account {account.pw_name!r}")
        else:
            subprocess.run([userdel, "--remove", account.pw_name], check=True)
            report.append(f"removed Linux account {account.pw_name!r}")

    for group in grp.getgrall():
        if group.gr_name not in group_names or group.gr_mem:
            continue
        if dry_run:
            report.append(f"would remove Linux group {group.gr_name!r}")
        else:
            subprocess.run([groupdel, group.gr_name], check=True)
            report.append(f"removed Linux group {group.gr_name!r}")


def create_linux_account(full_name, password, requested_uid=None):
    if os.geteuid() != 0:
        raise RuntimeError("Linux account creation requires root; run the importer as root")
    username = linux_username(full_name)
    existing = system_account(username)
    if existing is not None:
        # Existing Linux accounts belong to the system administrator. Do not
        # rename, move, or otherwise modify them during an import.
        return username, existing.pw_uid
    if b"\n" in password or b"\r" in password or b":" in password:
        raise RuntimeError("password for %r contains characters unsupported by chpasswd" % full_name)
    useradd = shutil.which("useradd") or "/usr/sbin/useradd"
    useradd_command = [useradd, "-m", "-d", os.path.join("/home", username),
                       "-c", linux_display_name(full_name),
                       "-s", SKLAFF_SHELL]
    if requested_uid is not None:
        useradd_command.extend(["-u", str(requested_uid)])
    try:
        grp.getgrnam(username)
    except KeyError:
        pass
    else:
        # useradd otherwise refuses to create a user when its private group
        # already exists. Reuse that group as the primary group.
        useradd_command.extend(["-g", username])
    useradd_command.append(username)
    subprocess.run(useradd_command, check=True)
    if password.startswith((b"$", b"_", b".")) or len(password) == 13:
        subprocess.run(["/usr/sbin/usermod", "-p", password.decode("ascii"), username], check=True)
    else:
        subprocess.run(["/usr/sbin/chpasswd"], input=username.encode("ascii") + b":" + password + b"\n",
                       check=True)
    account = pwd.getpwnam(username)
    plan = os.path.join(account.pw_dir, ".plan")
    with open(plan, "wb"):
        pass
    os.chown(plan, account.pw_uid, account.pw_gid)
    subprocess.run(["setfacl", "-m", "u:fingerd:r", plan], check=True)
    subprocess.run(["setfacl", "-m", "u:fingerd:--x", account.pw_dir], check=True)
    return username, account.pw_uid


def ensure_user(root, user_file, users, next_id, source_id, name, password, report, dry_run,
                skip_system_accounts):
    key = linux_username(name)
    if key in users:
        # Recreate the Linux account at the existing Sklaffkom UID, without
        # appending a duplicate Sklaffkom user record.
        if not dry_run and not skip_system_accounts:
            account, account_uid = create_linux_account(name, password, users[key])
            if account_uid != users[key]:
                raise RuntimeError("Linux account %r has UID %d, expected Sklaffkom UID %d" %
                                   (account, account_uid, users[key]))
            report.append(f"created Linux account {account!r}")
        return users[key], next_id
    account = None
    if not dry_run and not skip_system_accounts:
        # Sklaffkom passes this ID to getpwuid() when displaying status, so
        # new application records must use the Linux account's actual UID.
        used_uids = {account.pw_uid for account in pwd.getpwall()}
        used_uids.update(users.values())
        uid = max(next_id + 1, 1000)
        while uid in used_uids:
            uid += 1
        account, uid = create_linux_account(name, password, uid)
        if uid in users.values():
            raise RuntimeError("Linux UID %d for %r is already used by another Sklaffkom user" %
                               (uid, name))
    else:
        uid = max(next_id + 1, 1)
    users[key] = uid
    if not dry_run:
        append_new(user_file, (f"{uid}:0:".encode() + name + b"\n"))
        ensure_dir(os.path.join(root, "user", str(uid)))
        ensure_dir(os.path.join(root, "mbox", str(uid)))
        append_new(os.path.join(root, "user", str(uid), "confs"), b"0:\n")
        append_new(os.path.join(root, "user", str(uid), "sklaffrc"), b"")
        append_new(os.path.join(root, "mbox", str(uid), "mailbox"), b"0:0:0:0:0:14:0:Brevl}dan\n")
        if account is not None:
            report.append(f"ensured Linux account {account!r}")
    report.append(f"created user {name!r} as uid {uid}")
    return uid, uid


def parse_confs(path):
    result = {}
    max_id = 0
    for raw in split_lines(path):
        p = raw.rstrip(b"\r\n").split(b":", 7)
        if len(p) != 8:
            continue
        try:
            cid = int(p[0])
        except ValueError:
            continue
        result[source_text(p[7]).lower()] = (cid, p)
        max_id = max(max_id, cid)
    return result, max_id


def update_conf_last(path, cid, last):
    lines = split_lines(path)
    out = []
    changed = False
    for raw in lines:
        p = raw.rstrip(b"\r\n").split(b":", 7)
        if len(p) == 8 and int(p[0]) == cid:
            p[1] = str(last).encode()
            raw = b":".join(p) + b"\n"
            changed = True
        out.append(raw)
    if changed:
        atomic_replace(path, b"".join(out))


def existing_post_ids(root, cid):
    path = os.path.join(root, "db", str(cid))
    try:
        return {int(n) for n in os.listdir(path) if n.isdigit()}
    except FileNotFoundError:
        return set()


def ensure_conf(root, conf_file, confs, next_id, source_id, name, created, ctype, author, report, dry_run):
    key = name.lower()
    if key in confs:
        return confs[key][0], next_id
    cid = max(next_id + 1, 1)
    line = b":".join([str(cid).encode(), b"0", str(author).encode(), str(created).encode(), b"0", b"10", b"0", name]) + b"\n"
    if not dry_run:
        append_new(conf_file, line)
        ensure_dir(os.path.join(root, "db", str(cid)))
        append_new(os.path.join(root, "db", str(cid), "confrc"), b"")
    confs[key] = (cid, line.rstrip(b"\n").split(b":", 7))
    report.append(f"created conference {name!r} as {cid}")
    return cid, cid


def update_mailbox(root, uid, source_num, author, stamp, subject, body):
    directory = os.path.join(root, "mbox", str(uid))
    ensure_dir(directory)
    index = os.path.join(directory, "mailbox")
    lines = split_lines(index)
    last = 0
    for raw in lines:
        p = raw.rstrip(b"\r\n").split(b":", 7)
        if len(p) == 8 and p[0] == b"0":
            last = int(p[1])
            break
    new = last + 1
    body_lines = body.count(b"\n")
    post = f"{new}:{author}:{stamp}:0:0:0:{body_lines}:0\n".encode() + subject + b"\n" + body
    append_new(os.path.join(directory, str(new)), post)
    replaced = False
    out = []
    for raw in lines:
        p = raw.rstrip(b"\r\n").split(b":", 7)
        if len(p) == 8 and p[0] == b"0" and not replaced:
            p[1] = str(new).encode()
            raw = b":".join(p) + b"\n"
            replaced = True
        out.append(raw)
    if not replaced:
        out.append((f"0:{new}:0:0:0:14:0:".encode() + b"Brevl}dan\n"))
    atomic_replace(index, b"".join(out))


def ensure_memberships(root, uid, source_conferences, conf_map, report, dry_run):
    if not source_conferences:
        return
    directory = os.path.join(root, "user", str(uid))
    path = os.path.join(directory, "confs")
    existing = set()
    for raw in split_lines(path):
        try:
            existing.add(int(raw.split(b":", 1)[0]))
        except (ValueError, IndexError):
            continue
    additions = []
    for source_conf in source_conferences:
        destination = conf_map.get(source_conf)
        if destination is not None and destination not in existing:
            additions.append((destination, source_conf))
            existing.add(destination)
    if not additions:
        return
    if not dry_run:
        ensure_dir(directory)
        append_new(path, b"".join(str(destination).encode() + b":\n"
                                  for destination, unused in additions))
    report.append("added %d conference memberships for uid %d" %
                  (len(additions), uid))


def set_sklaff_owner(root):
    """Set ownership of every non-symlink in the Sklaffkom tree."""
    if os.geteuid() != 0:
        raise RuntimeError("setting Sklaffkom ownership requires root")
    try:
        owner = pwd.getpwnam("sklaff")
        group = grp.getgrnam("sklaff")
    except KeyError:
        raise RuntimeError("cannot find sklaff user and group")

    for directory, subdirectories, files in os.walk(root, followlinks=False):
        for name in subdirectories + files:
            path = os.path.join(directory, name)
            if not os.path.islink(path):
                os.chown(path, owner.pw_uid, group.gr_gid)
    if not os.path.islink(root):
        os.chown(root, owner.pw_uid, group.gr_gid)


def import_file(input_path, root, dry_run, skip_system_accounts):
    etc = os.path.join(root, "etc")
    user_file = os.path.join(etc, "user")
    conf_file = os.path.join(etc, "conf")
    ledger = os.path.join(root, "etc", ".nikom-imported")
    users, next_user = read_users(user_file)
    confs, next_conf = parse_confs(conf_file)
    user_map, conf_map, memberships = {}, {}, []
    posts = []
    unread_states = {}
    report = []
    done = set(x.rstrip(b"\r\n") for x in split_lines(ledger))
    post_map.clear()
    source_names = {}
    for source_id, name, password in exported_users(input_path):
        uid, next_user = ensure_user(root, user_file, users, next_user, source_id,
                                     name, password, report, dry_run, skip_system_accounts)
        user_map[source_id] = uid
        source_names[source_id] = name

    with open(input_path, "rb") as source:
        first = source.readline().rstrip(b"\r\n")
        if first != b"NIKOM-MIGRATION-1":
            raise SystemExit("unsupported migration file")
        for raw in source:
            p = raw.rstrip(b"\r\n").split(b"|")
            if not p or p[0] == b"":
                continue
            key = raw.rstrip(b"\r\n")
            if p[0] == b"U":
                member_ids = b64(p[5]) if len(p) > 5 else b""
                source_conferences = []
                for value in member_ids.split(b","):
                    if value:
                        try:
                            source_conferences.append(int(value))
                        except ValueError:
                            continue
                memberships.append((int(p[1]), source_conferences))
            elif p[0] == b"C":
                name = source_text(b64(p[4]))
                cid, next_conf = ensure_conf(root, conf_file, confs, next_conf, int(p[1]), name, int(p[2]), int(p[3]), 0, report, dry_run)
                conf_map[int(p[1])] = cid
            elif p[0] == b"P":
                if key not in done:
                    posts.append((key, p))
            elif p[0] == b"R" and len(p) == 3:
                unread_states[int(p[1])] = decode_unread_state(p[2])
            elif p[0] == b"M":
                if key in done:
                    continue
                owner = user_map.get(int(p[1]))
                if owner is None:
                    report.append(f"skipped letter {p[2]}: recipient user was not exported")
                    continue
                letter_date = b64(p[7]) if len(p) > 7 else b""
                stamp = letter_timestamp(letter_date) if clean_name(letter_date) else 0
                try:
                    source_author = int(clean_name(b64(p[4])))
                except ValueError:
                    source_author = 0
                author = user_map.get(source_author, 0)
                subject = source_text(b64(p[8]))
                body = source_text(b64(p[9]))
                metadata = []
                from_name = source_names.get(source_author)
                from_value = from_name if from_name is not None else source_text(b64(p[4]))
                for label, field in ((b"System-ID", p[3]),
                                     (b"To", p[5]), (b"Reply", p[6]),
                                     (b"Date", p[7])):
                    value = source_text(b64(field))
                    if value:
                        metadata.append(label + b": " + value + b"\n")
                if from_value:
                    metadata.insert(1, b"From: " + from_value + b"\n")
                if metadata:
                    body = b"".join(metadata) + b"\n" + body
                if not dry_run:
                    update_mailbox(root, owner, int(p[2]), author, stamp, subject, body)
                append_new(ledger, key + b"\n") if not dry_run else None

    for source_user, source_conferences in memberships:
        uid = user_map.get(source_user)
        if uid is not None:
            ensure_memberships(root, uid, source_conferences, conf_map, report, dry_run)

    next_post = {}
    for unused_key, p in posts:
        cid = conf_map.get(int(p[1]))
        if cid is None:
            continue
        if cid not in next_post:
            next_post[cid] = max(existing_post_ids(root, cid) or {0})
        next_post[cid] += 1
        post_map[(int(p[1]), int(p[2]))] = next_post[cid]

    for key, p in posts:
        cid = conf_map.get(int(p[1]))
        if cid is None:
            report.append(f"skipped post {p[2]}: conference was not exported")
            continue
        author = user_map.get(int(p[3]), 0)
        num = post_map[(int(p[1]), int(p[2]))]
        comment = 0
        reply_conf = int(p[7])
        if int(p[5]) and (reply_conf, int(p[5])) in post_map:
            comment = post_map[(reply_conf, int(p[5]))]
        body, body_lines = post_body(b64(p[9]))
        if len(p) > 10 and p[10]:
            footnote = source_text(b64(p[10]))
            if footnote:
                body = body.rstrip(b"\n") + b"\n\nFootnote:\n" + footnote
                body_lines = body.count(b"\n")
        subject = post_subject(b64(p[8]))
        post = f"{num}:{author}:{int(p[4])}:{comment}:{cid if comment else 0}:{user_map.get(int(p[6]), 0)}:{body_lines}:0\n".encode() + subject + b"\n" + body
        if not dry_run:
            append_new(os.path.join(root, "db", str(cid), str(num)), post)
            update_conf_last(conf_file, cid, num)
            append_new(ledger, key + b"\n")

    posts_by_conf = {}
    for source_conf, source_num in post_map:
        destination_conf = conf_map.get(source_conf)
        if destination_conf is not None:
            posts_by_conf.setdefault(source_conf, []).append((source_num, post_map[(source_conf, source_num)]))
    for source_uid, state in unread_states.items():
        uid = user_map.get(source_uid)
        if uid is None:
            continue
        read_by_conf = {}
        for source_conf, source_posts in posts_by_conf.items():
            destination_conf = conf_map.get(source_conf)
            if destination_conf is None:
                continue
            for source_num, destination_num in source_posts:
                if post_was_read(state, source_conf, source_num):
                    read_by_conf.setdefault(destination_conf, []).append(destination_num)
        for destination_conf, numbers in read_by_conf.items():
            merge_read_numbers(os.path.join(root, "user", str(uid), "confs"),
                               destination_conf, numbers, dry_run)
    return report


post_map = {}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("input")
    ap.add_argument("--sklaffdir", default="/usr/local/sklaff")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--skip-system-accounts", action="store_true",
                    help="do not create Linux login accounts (for testing only)")
    args = ap.parse_args()
    root = os.path.abspath(args.sklaffdir)
    if not args.dry_run:
        ensure_dir(os.path.join(root, "etc"))
    lock_path = os.path.join(root, "etc", ".nikom-import.lock")
    with open(lock_path, "a+b") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        cleanup_report = []
        cleanup_linux_accounts(imported_linux_usernames(args.input), cleanup_report, args.dry_run)
        for line in cleanup_report:
            print(line)
        for line in import_file(args.input, root, args.dry_run, args.skip_system_accounts):
            print(line)
        if not args.dry_run:
            set_sklaff_owner(root)


if __name__ == "__main__":
    main()
