The bridge synchronizes one SklaffKOM conference with one Mastodon account. [You can see this in action here](https://mastodon.melin.org/@sklaffkom)! 

It uses only Python's standard library.

Install the bridge and service as root:

```sh
install -d -o root -g root -m 0755 /usr/local/libexec/sklaffkom

install -o sklaff -g sklaff -m 0755 mastodon_bridge.py /usr/local/libexec/sklaffkom/mastodon_bridge.py

install -o root -g sklaff -m 0640 mastodon.conf.example \
  /usr/local/sklaff/etc/mastodon.conf

install -o root -g root -m 0644 sklaffkom-mastodon-bridge.service \
  /etc/systemd/system/sklaffkom-mastodon-bridge.service
```

Edit `/usr/local/sklaff/etc/mastodon.conf` and set `instance`, `access_token`,
and the existing conference name or number. The token file must remain mode
`0600` or `0640` and make sure user and group sklaff owns it. 

The Mastodon token needs `read:accounts`, `read:statuses`, `read:notifications`, and `write:statuses` permissions. 

Start it with:

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now sklaffkom-mastodon-bridge.service
sudo journalctl -u sklaffkom-mastodon-bridge.service -f
```

The state file is `/usr/local/sklaff/etc/mastodon-state.json`. It records the
remote/local ID mapping and is written atomically. Back it up with the Sklaff
database; deleting it can cause already-published local posts to be sent again.

