UPLINK: RECONNECTED
===================

An unofficial mod for the game Uplink by Introversion Software. It keeps the game as it is
and adds to it. It has its own folder for saved agents and leaves Uplink as it is.


What is new
-----------

- Missions: plant a file, change a medical record or a DNS record, find or close a bank
  account, free an agent. Contracts have several jobs against one rival, paid with a bonus
  at the end. Reply to the mail to accept.
- Two side stories, each with two ends. Watch the news and your mail.
- New jobs: redirect a consignment before it departs, collect a company's traffic for some
  days, change what is in the news.
- Companies remember you. Friends pay more, enemies strike back, and your reputation
  decides who hires you. Delete your logs and nobody knows that it was you.
- A rival who takes jobs, races against you, and can become an ally or an enemy.
- Prototypes: six programs that nobody sells. Find out where one is.
- The File Viewer shows what is in the files you copy.
- Missions can go wrong: the administrator logs in, the file has moved, or the client has
  not told you everything.
- Software: twice as many entries in the shop, among them VSEC Cracker, Trace Jammer,
  Backdoor and LAN Agent.
- Tools for the new jobs: Token Cloner, Packet Sniffer, ARP Poisoner, Retina Printer, Ping
  and Latency Masker.
- Backdoors leave an account on a computer where you are the administrator. Somebody will
  find it after some days or weeks.
- Compilers: software companies keep source code and patches on their internal servers.
  With the compilers of the shop they become better programs than those that are sold.
- Hardware: faster processors and modems, RAM, cooling, and up to five gateways.
- Security: sentries, bandwidth monitors, server encryption, VDPIN and VSEC locks, token
  locks, retina scanners, and servers that refuse a slow route.
- Computers: databases of medical records, freight and news, name servers, personal
  computers.
- Desktop: notes, a mission list, a mail archive, a connection manager, keyboard shortcuts.
- Mail from strangers. Be careful with their files.

The whole list: https://github.com/007hacky007/uplink-reconnected/blob/master/CHANGES.md

Agents from the time when the mod had another name are taken over at the first start.
Start a new agent to meet everything that version 1.2 adds.

- Music: eight new songs, and your own. Put them into the folder "music" beside your saved
  agents (see "Starting"), then switch them on in the options for the sound. OGG, XM, IT, S3M
  and MOD files work.


You need Uplink
---------------

Uplink: Reconnected will execute only if a copy of Uplink, purchased from Introversion
Software or one of its licensed distributors, is also installed on the machine. The versions
of Steam and GOG both work:

    https://store.steampowered.com/app/1510/
    https://www.gog.com/en/game/uplink_hacker_elite

It looks for that copy each time it starts, and takes most of its pictures, sounds and music
out of it. The free demo is not enough.

Beside the icon of Uplink, this package has only what the mod added or changed.

The Windows version needs Windows 10 of May 2019 or later, the Mac version macOS 11.


Starting
--------

Start the program "uplink-reconnected" ("Uplink Reconnected" on macOS). It looks for Uplink
in the usual places, asks you for its folder when it is not there, and remembers it. If the
game ends with an error, it shows the end of the log.

macOS stops a program without Apple's signature once. Open it, close the message, then
choose "Open Anyway" in System Settings, Privacy & Security.

On the command line:

    uplink-reconnected --check             only say what was found
    uplink-reconnected --uplink FOLDER     the folder in which Uplink is installed
    uplink-reconnected --console           ask nothing, show no window
    uplink-reconnected -- --windowed       everything after -- goes to the game

Settings and saved agents are in:

    Linux      ~/.uplink-reconnected
    Windows    %APPDATA%\Uplink Reconnected
    macOS      ~/Library/Application Support/Uplink Reconnected


Music by others
---------------

    Outbreak            by Andreas Viklund, CC BY 4.0
                        https://archive.org/details/andreas-viklund-retrospective-1996-2021
    Genertater          by OverCoat, CC BY 3.0
    Laboratorious       by OverCoat, CC BY 3.0
                        https://archive.org/details/Overcoat-ACyberpunkAdventureEp
    AmbiPur             by Prop, CC BY 3.0
    Swimmer Nation      by Prop, CC BY 3.0
                        https://archive.org/details/jamendo-172745
    Tira                by Toni Keskitalo, CC BY 3.0
                        https://archive.org/details/Anno_amini

CC BY 4.0 is https://creativecommons.org/licenses/by/4.0/ and CC BY 3.0 is
https://creativecommons.org/licenses/by/3.0/. The songs were converted to Ogg Vorbis at
22050 Hz and made louder or quieter, nothing else was changed. The musicians have nothing to
do with this mod.


Passing it on
-------------

Uplink's licence wants every modification to need an installed copy of Uplink. Please leave
the check for it in when you change something.

Uplink belongs to Introversion Software. Much of this mod builds on earlier work by the
Ferrous Moon team, see https://github.com/007hacky007/uplink-reconnected.
The libraries in this package have their own licences, see the folder "licences".
