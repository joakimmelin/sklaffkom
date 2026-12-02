#!/usr/bin/env python3
"""Synchronize one SklaffKOM conference with one Mastodon account."""

import configparser
import datetime as dt
import fcntl
import html
import json
import os
import pathlib
import re
import time
import urllib.error
import urllib.parse
import urllib.request


# SklaffKOM stores the six Swedish letters below using single-byte SF7
# markers.  Keep the bridge's API values as Unicode and convert only when
# crossing the database file boundary.
SF7_TO_UNICODE = str.maketrans({
    "}": "å", "{": "ä", "|": "ö",
    "]": "Å", "[": "Ä", "\\": "Ö",
})
UNICODE_TO_SF7 = str.maketrans({
    "å": "}", "ä": "{", "ö": "|",
    "Å": "]", "Ä": "[", "Ö": "\\",
})


def sf7_text(value):
    """Decode SklaffKOM SF7 bytes to the bridge's Unicode representation."""
    return value.decode("latin-1").translate(SF7_TO_UNICODE)


def sf7_bytes(value):
    """Encode bridge Unicode text for SklaffKOM's SF7 database files."""
    return value.translate(UNICODE_TO_SF7).encode("utf-8")


def die(message):
    raise RuntimeError(message)


def read_config(path):
    mode = os.stat(path).st_mode & 0o777
    if mode & 0o007:
        die("configuration must not be accessible to other users: " + path)
    parser = configparser.ConfigParser()
    if not parser.read(path):
        die("cannot read configuration " + path)
    if not parser.has_section("mastodon"):
        die("configuration is missing [mastodon]")
    section = parser["mastodon"]
    required = ("instance", "access_token", "conference")
    missing = [key for key in required if not section.get(key, "").strip()]
    if missing:
        die("configuration is missing: " + ", ".join(missing))
    return {
        "instance": section.get("instance").rstrip("/"),
        "access_token": section.get("access_token").strip(),
        "conference": section.get("conference").strip(),
        "poll_seconds": max(10, section.getint("poll_seconds", fallback=60)),
        "visibility": section.get("visibility", "unlisted").strip(),
    }


def api(config, method, path, form=None):
    url = config["instance"] + path
    data = None
    headers = {"Authorization": "Bearer " + config["access_token"],
               "User-Agent": "sklaffkom-mastodon-bridge/1"}
    if form is not None:
        data = urllib.parse.urlencode(form).encode("utf-8")
        headers["Content-Type"] = "application/x-www-form-urlencoded"
    request = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            return json.load(response)
    except urllib.error.HTTPError as error:
        detail = error.read(4096).decode("utf-8", "replace")
        raise RuntimeError("Mastodon API %s %s: HTTP %s %s" %
                           (method, path, error.code, detail)) from error


def source_text(value):
    return sf7_text(value) if isinstance(value, bytes) else value


def read_lines(path):
    try:
        return pathlib.Path(path).read_bytes().splitlines(True)
    except FileNotFoundError:
        return []


def conference(root, wanted):
    wanted_folded = wanted.casefold()
    for raw in read_lines(os.path.join(root, "etc", "conf")):
        fields = raw.rstrip(b"\r\n").split(b":", 7)
        if len(fields) != 8:
            continue
        try:
            number = int(fields[0])
        except ValueError:
            continue
        name = source_text(fields[7])
        if wanted.isdigit() and number == int(wanted):
            return number, name
        if name.casefold() == wanted_folded:
            return number, name
    die("conference not found: " + wanted)


def parse_post(path):
    raw = pathlib.Path(path).read_bytes()
    lines = raw.splitlines(True)
    if len(lines) < 2:
        return None
    header = lines[0].rstrip(b"\r\n").split(b":")
    if len(header) < 8:
        return None
    try:
        values = [int(header[index]) for index in (0, 1, 2, 3, 4, 5, 6)]
    except ValueError:
        return None
    body = sf7_text(b"".join(lines[2:]))
    return {
        "num": values[0], "author": values[1], "time": values[2],
        "comment_num": values[3], "comment_conf": values[4],
        "comment_author": values[5], "size": values[6],
        "subject": sf7_text(lines[1].rstrip(b"\r\n")),
        "body": body,
    }


def post_path(root, conf, number):
    return os.path.join(root, "db", str(conf), str(number))


def posts(root, conf):
    directory = pathlib.Path(root) / "db" / str(conf)
    if not directory.is_dir():
        return []
    result = []
    for entry in sorted(directory.iterdir(), key=lambda item: int(item.name)
                        if item.name.isdigit() else -1):
        if entry.name.isdigit():
            post = parse_post(entry)
            if post is not None:
                result.append(post)
    return result


def marker(body, name):
    prefix = name + ":"
    for line in body.splitlines():
        if line.startswith(prefix):
            return line[len(prefix):].strip()
    return ""


def mastodon_status(post, parent_id, config):
    text = post["subject"]
    if post["body"]:
        text += "\n\n" + post["body"].rstrip("\n")
    form = {"status": text[:500], "visibility": config["visibility"]}
    if parent_id:
        form["in_reply_to_id"] = parent_id
    return api(config, "POST", "/api/v1/statuses", form)


def status_time(status):
    try:
        return dt.datetime.fromisoformat(status["created_at"].replace("Z", "+00:00"))
    except (KeyError, ValueError):
        return dt.datetime.min.replace(tzinfo=dt.timezone.utc)


def write_post(root, conf, post, parent, state):
    directory = pathlib.Path(root) / "db" / str(conf)
    conf_path = pathlib.Path(root) / "etc" / "conf"
    with open(conf_path, "r+b") as conf_file:
        fcntl.flock(conf_file, fcntl.LOCK_EX)
        entries = [int(entry.name) for entry in directory.iterdir()
                   if entry.name.isdigit()]
        number = max(entries or [0]) + 1
        parent_num, parent_conf = (parent if parent else (0, 0))
        body = ("Mastodon-ID: " + post["id"] + "\n" +
                "Mastodon-URL: " + post.get("url", "") + "\n" +
                "Mastodon-Author: " + post.get("account", {}).get("acct", "") +
                "\n\n" + post.get("content", ""))
        body = re.sub(r"<br\s*/?>", "\n", body, flags=re.IGNORECASE)
        body = re.sub(r"</p\s*>", "\n", body, flags=re.IGNORECASE)
        body = re.sub(r"<[^>]*>", "", body)
        body = html.unescape(body)
        body_lines = body.count("\n")
        subject = (post.get("spoiler_text") or "Mastodon")[:255].replace("\n", " ")
        stamp = int(status_time(post).timestamp())
        record = (f"{number}:0:{stamp}:{parent_num}:{parent_conf}:0:{body_lines}:0\n"
                  + subject + "\n" + body)
        tmp = directory / ("." + str(number) + ".mastodon.tmp")
        tmp.write_bytes(sf7_bytes(record))
        os.replace(tmp, directory / str(number))
        conf_file.seek(0)
        lines = conf_file.read().splitlines(True)
        updated = []
        for raw in lines:
            fields = raw.rstrip(b"\r\n").split(b":", 7)
            if len(fields) == 8 and int(fields[0]) == conf:
                fields[1] = str(number).encode()
                raw = b":".join(fields) + b"\n"
            updated.append(raw)
        conf_file.seek(0)
        conf_file.truncate()
        conf_file.write(b"".join(updated))
        conf_file.flush()
        os.fsync(conf_file.fileno())
    state["remote_to_local"][post["id"]] = [conf, number]
    state["local_to_remote"]["%s:%s" % (conf, number)] = post["id"]
    return number


def run_once(root, config, state):
    conf, _ = conference(root, config["conference"])
    account = api(config, "GET", "/api/v1/accounts/verify_credentials")
    account_id = account["id"]
    state.setdefault("local_to_remote", {})
    state.setdefault("remote_to_local", {})
    for post in posts(root, conf):
        key = str(post["num"])
        if marker(post["body"], "Mastodon-ID"):
            continue
        if "%s:%s" % (conf, key) in state["local_to_remote"]:
            continue
        parent_id = None
        if post["comment_num"]:
            parent_id = state["local_to_remote"].get(
                "%s:%s" % (post["comment_conf"] or conf, post["comment_num"]))
        remote = mastodon_status(post, parent_id, config)
        state["local_to_remote"]["%s:%s" % (conf, key)] = remote["id"]
        state["remote_to_local"][remote["id"]] = [conf, post["num"]]

    since = state.get("last_status_id")
    path = "/api/v1/accounts/%s/statuses?exclude_replies=false&limit=40" % account_id
    if since:
        path += "&since_id=" + urllib.parse.quote(str(since))
    incoming = api(config, "GET", path)
    notifications = api(config, "GET", "/api/v1/notifications?types[]=mention&limit=40")
    statuses = {item["id"]: item for item in incoming}
    for notification in notifications:
        status = notification.get("status")
        if status:
            statuses[status["id"]] = status
    for status in sorted(statuses.values(), key=status_time):
        if status["id"] in state["remote_to_local"]:
            continue
        parent = state["remote_to_local"].get(status.get("in_reply_to_id"))
        write_post(root, conf, status, tuple(parent) if parent else None, state)
        state["last_status_id"] = max(str(state.get("last_status_id", "0")), str(status["id"]),
                                       key=lambda value: int(value))
    return state


def main():
    root = os.path.abspath(os.environ.get("SKLAFFDIR", "/usr/local/sklaff"))
    config_path = os.environ.get("SKLAFF_MASTODON_CONFIG",
                                os.path.join(root, "etc", "mastodon.conf"))
    config = read_config(config_path)
    lock_path = os.path.join(root, "etc", ".mastodon-bridge.lock")
    state_path = os.path.join(root, "etc", "mastodon-state.json")
    with open(lock_path, "a+") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        while True:
            try:
                try:
                    with open(state_path, encoding="utf-8") as state_file:
                        state = json.load(state_file)
                except FileNotFoundError:
                    state = {}
                state = run_once(root, config, state)
                temporary = state_path + ".tmp"
                with open(temporary, "w", encoding="utf-8") as state_file:
                    json.dump(state, state_file, indent=2, sort_keys=True)
                    state_file.write("\n")
                os.chmod(temporary, 0o600)
                os.replace(temporary, state_path)
            except Exception as error:
                print("mastodon bridge: %s" % error, flush=True)
            time.sleep(config["poll_seconds"])


if __name__ == "__main__":
    main()
