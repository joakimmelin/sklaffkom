# Migrate from NiKom to Sklaffkom: the why

These are two Python scripts developed to export all user data, letters, conferences and posts from [NiKom](https://github.com/punktniklas/NiKom) to [Sklaffkom](https://github.com/joakimmelin/sklaffkom). I've been working on this for some time for a very simple reason:  I run a [NiKom based BBS](https://www.deltacity.se) that's been online for 10+ years and have over 200 users and close to 30000 posts in a number of conferences. Problem is, even though NiKom is a very fine, very stable, piece of software it also requires a Amiga computer, physical or emulated. I've been running this in a emulated Amiga 3000 for a couple of years now and I'm tired of running a virtual Windows 10 PC in Proxmox and then run a emulated Amiga under that with all the issues that comes with it. Yes I know I can emulate a Amiga in Linux but it still eats CPU like popcorn and it has it's separate issues with mouse tracking, etc. 

Since NiKom is running an emulated Amiga it also suffers from the TCP/IP implementation that the Amiga OS brings with it. I wanted my users to be able to stay online in my BBS 24/7 if they wanted to - with NiKom this becomes a challenge since NiKom has to launch separate executables for each node available for logins and I also have to run a [protection script](https://github.com/punktniklas/NiKom/tree/master/Extras/Botcheck) before any telnet logins to make sure script kiddies doesn't bring the system down with repeated login attempts.  

I'm not dumping on NiKom here - it's a VERY fine piece of software written by a fellow swede (a very nice person too) but it is a product of it's time and for me it's not really working out anymore. 

Also: there is a personal reason to do this move. I wanted to move from NiKom to Sklaffkom since I spend most of my time tinkering with the latter anyway and it was always my dream as a young lad to run a big Sklaffkom system. (other kids my age dreamed of fame, fortune and unlimited pizza. I'm built differently...)

Anyway - this is a very simple instruction on how to do that. 

# The what

What works (export from NiKom): 

* Export of users and their passwords (unless you run NiKom with a encrypted database, then I have no idea how to solve it)
* Export of letters, conferences, posts complete with conference names, dates of each post and comments to each post. 
* Export of status of already read posts, ie you shouldn't have to read them again.

What works (tested with import to Sklaffkom):

* Local user accounts are created in Linux. If a user account in NiKom is created with surname and lastname (ie: Bob Smith) the user Linux login becomes "bobsmith" and the full name (ie: Bob Smith) is set in ```/etc/passwd``` and is thus displayed in Sklaffkom as usual. If a user simply created a NiKom account named "Bob" then the Linux login becomes "bob".
* When creating local accounts and Sklaffkom accounts, the import script makes sure the UID matches between Linux and Sklaffkom. 
* Each imported user gets the correct shell set in /etc/passwd (ie: /usr/local/bin/sklaffkom). 
* All letters are imported to each user with the correct timestamp in UTF-8. When date and time for letters are missing or malformed they are imported with a null value (0). This seems to be the only way forward. The date format in NiKom does not match the date format in Sklaffkom and for some reason this became a big issue.
* If a user already exists in both systems the accounts are completely merged.
* If an import fails for some reason you can re-runt the import script again and it will delete all the Linux accounts previously created. 
* All conferences are created with the same name as in NiKom in UTF-8.
* All conference posts are imported with the correct author name, post date, subject and body. All in UTF-8.
* All footnotes to conference posts are imported properly. 
* All conference memberships are preserved from NiKom and a user should not have to re-join a conference again.
* Correct file ownership of the Sklaffkom database is set after import is complete even if script is run as root.
* Reuses matching conferences case insensitively and adds imported posts after existing post ID.
* Footnotes to a post works. 
* Preserves matched conference metadata.
* Stops rewriting previously imported posts and letters.
* Keeps metadata updates only for conferences created by the import.

# How to do it

Copy the NiKom data volume from the Amiga to the Sklaffkom computer (stop NiKom before running this). Then copy the complete
data root containing folders `DatoCfg`, `Users`, and `Moten`, to `~/backup`. Then run:

```sh
python3 ../NiKom/Tools/NiKomExport/nikom_export.py
```

This reads `~/backup` and writes `~/code/NikomExport.dat`. Pass the data root and output path as positional arguments to override those defaults.

The reader expects the original big-endian NiKom files and stops on truncated records. It does not modify the NiKom data.

Disable all Sklaffkom logins and then run: 

```sh
python3 tools/nikom_import.py NikomExport.dat --sklaffdir /usr/local/sklaff
```

Use `--dry-run` first to check what will be done. The importer uses an exclusive lock and a source-record ledger. User and conference names are matched case-insensitively. New users receive synthetic Sklaff IDs and mailbox directories; they are application records, and a Rocky Linux account whose username is the first name, full name is the GECOS value, password is copied from NiKom, and shell is `/usr/local/bin/sklaffkom`. Run as root. Existing users, conferences, letters,
posts, and memberships are never replaced. NiKom conference memberships are added to each imported user's `confs` file. Existing conference metadata is updated only to advance its last-post counter. Use `--skip-system-accounts` only for tests.

Since you may need to run this script several times, it's constructed to first delete any user accounts and their user groups in Linux and Sklaffkom that match the accounts in the NiKom database dump. 

Make sure all Sklaffkom database files are owned by user and group sklaff. The import script will do this for you but check anyway - Sklaffkom will crash otherwise. 

# Other things

The import script also creates a file called ```mailtoss.sh``` in the Sklaffkom directory which adds all the imported users and the line ```/usr/local/bin/mailtoss <username>".  This may be helpful since it enables email import for the imported users, which may be quite a few (in my case 200+ users).  Check the script properly before running it and make sure it has correct permissions set. 

The script also creates a .plan file in each directory and sets the correct permissons for that file: 

```
setfacl -m u:fingerd:r /home/username/.plan
setfacl -m u:fingerd:--x /home/username
```
This assumes that you have ```fingerd``` installed. Read the guide [here](https://github.com/joakimmelin/sklaffkom/wiki/install-fingerd-on-modern-linux). 

