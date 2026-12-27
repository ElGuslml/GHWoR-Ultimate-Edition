# Downloadable content (DLC)

**Status: working (2026-11-10).** The player's DLC folder: the game reads Xbox 360 content packages where they are
(0.1.1-beta.2 on; before, the launcher extracted each package). A package made for Guitar Hero 5, the Megadeth Track
Pack, adds its three songs to Quickplay+: 113 songs with it, 110 without.

## Your DLC folder (0.1.1-beta.2)

GH Warriors of Rock Launcher's DLC page takes the folder where the player keeps their packages (STFS files: LIVE, PIRS
or CON, in it and its subfolders), as many games' as they like; the other ElGus Recomps launchers can use the same
folder. The launcher reads each package's header and the names at its root, checks it against this game's rule (below,
"Which packages the game reads"), and writes the game's list,
`userdata\0000000000000000\41560883\content_packages.txt`, with the packages on. The game (the SDK's change 80) lists
those packages as its downloadable content and reads them from their files: nothing is copied, written or deleted. The
page groups the packages by the game they were made for, each with a switch (a group's switch turns all of it); those
the game cannot resolve come turned off. The folder and the player's choices are in `dlc_library.txt` beside the list;
the folder is read again each time the launcher opens (`kDlcMode = kFolder` in `launcher/game.h`, launcher 3.17).

Packages installed by an earlier launcher (extracted into `userdata\0000000000000000\41560883\00000002\<package>\` by
`GHWoRRecomp.exe --install_content=<package>`) keep working and show as "Installed copies". One that is also in the DLC
folder (the same file name, or the same name and size) shows once, as the copy the game reads; "Remove copies" deletes
those copies after a confirmation, and the folder's packages take their place.

Checked with a collection of 191 packages on a hard disk (Guitar Hero 5's, World Tour's and the community's): 154 for
this game, each mounted from its file when the game asks (6-11 ms for the community's packs).

## What was checked

The game's executable names Guitar Hero 5 (`41560840`), World Tour (`4156081A`) and `415607F7` as alternate titles, so
the SDK lists their content too, as the console does. It looks for `b%s_song.pak` in a package, Guitar Hero 5's song
files, and for manifests of its own (`cmanifest_%x.pak`).

- The Megadeth Track Pack, extracted as the page does into this game's folder: Quickplay+'s list shows 113 songs; the
  same route without it, 110. No errors in the log.
- Not tried: playing one of its songs, a package made for Warriors of Rock, and the other alternate titles' packages.

## Many packages: "Disc Read Error" at start (fixed in 0.1.1-beta.1, SDK change 78)

A player's collection of 190 packages (806 songs) showed the "Disc Read Error" dialog a few seconds after starting,
during "Checking for downloadable content...". The game lists its content one package at a time with the XDK's
asynchronous `XEnumerate`, which ends each call with `ObDereferenceObject` on the enumerator. The SDK looked that
object up through a handle it keeps in a dispatch header, which an enumerator does not have: after the first call it
released whatever object had taken a freed handle, sometimes a file the game had just opened, and the game's next read
of it failed. Now the object is found by its guest address. Reproduced with 190 packages (copies of three): 7 runs of 7
before, none of 5 after. Details: GHMetalRecomp's `local_docs/39-dlc-disc-read-error.md`.

## The search repeated on the way to the song list (fixed, played)

**Symptom.** After another player joined, or a second controller went off or came back, opening the song list showed
"Checking for downloadable content..." again and took as long as the start's search: 4 s with 145 packages, 15 s and more with 622.

**Cause.** `will_scan_dlc` keeps who is signed in on each controller and searches again when that changes, since on the
console a profile brings its own content. Here the others are guests of the one profile, signed in while their controller is
connected.

**Fix.** A guest counts as nobody there, as in the game's own `should_scan_dlc` (`PatchWillScanDlc`,
`src/imported_scripts.cpp`). The songs' results are already prepared for the four places at the start.

## Which packages the game reads (launcher 3.15.0)

The game's DLC script (`5A4B6A0C`) resolves every content folder as Guitar Hero 5's does: it knows a package by the
QBKey of its display name (lower case, any other character than a letter or digit an underscore; `sub_823B0A48`) and
reads it if the key is in the content index on its disc (815 keys in 399 entries,
Guitar Hero 5's DLC and Death Magnetic among them: `launcher/dlc_disc_names.h`), in a manifest of another package, or
if the package carries `cmanifest_<key>.pak.xen`. The Megadeth Track Pack has no `cmanifest`; the disc's index names
it. A folder it cannot resolve it reports damaged ("Content package %a is damaged or unreadable"). In Guitar Hero 5,
where the same check turns off every DLC, a player's packages of another game did that (GH5Recomp's `docs/technical/dlc.md`).

GH Warriors of Rock Launcher 3.15.0 checks each installed package the same way (`kDlcRule` in `launcher/game.h`) and
turns off the ones the game cannot resolve: their folders move to `userdata\0000000000000000\41560883\Disabled DLC`,
where the game does not look. Each package has a switch; one turned on by the player stays on. Checked against the
packages at hand (Megadeth's and a Death Magnetic stand-in kept on, Guitar Hero II's turned off), not in the game:
this game logs no request for a missing manifest.

The name is cut at 42 characters, XCONTENT's display name length: the community's packs with longer names carry the
manifest of their first 42 ("All Nightmare Long - GHWT", "Free Bird Wii Edition"), so the rule uses 42
(`sub_823B0A48` copies 45).

## A different song count at each start: the community's packs need the Customs Database (2026-11-10)

A player with 190 packages, the community's among them, saw 800, 802, 806 and 891 songs in Quickplay+ on five starts
with nothing changed in between. Another player's collection gave 874 every time: it had the community's
"GH:WoR Customs Database" package (the "custom cache"). With that package in the DLC folder the first player's count
stays the same too (the players' check and Gustavo's).

The game resolves its content folders in a random order (script `5A4B6A0C`): it picks an unresolved folder at random
(`sub_823B12F0`, the game's own random numbers seeded from the clock), loads its `cmanifest`, and repeats until none
is left or until a manifest resolves nothing new; any folder still unresolved is marked damaged. The order changes at
every start, on a console too. The Customs Database (`cmanifest_a6844ca7.pak.xen`, `cdl2000000000.pak.xen`,
`cdl2000000000_text.pak.xen`: 955 album and song titles) resolves no other folder: it brings text that the
community's packs refer to. Why the count varies without it is not known: in the collection at hand every package
resolves in any order. Candidates: a file table limited to 17035 entries, filled in resolution order
(`sub_823B21B8`); songs whose titles only the Customs Database defines; song data that loads faster here than from
the console's disk.

Guitar Hero II and III packages are never read: they are not in the disc's index, carry no manifest, and no other
package names them. The game marks them damaged whatever the order, which is why the launcher turns them off.

If this is reported again, ask whether the Customs Database is in the DLC folder. Details:
`local_docs/15-dlc-inconsistent-loading.md` (not published).

## Every package's songs, without the Customs Database (launcher next, 2026-12-14)

**Symptom.** A community song made for Warriors of Rock ("El Noa Noa", a single package) was on the DLC page, turned
on, and missing from Quickplay+, with the "GH:WoR Customs Database" on or off.

**Cause.** A package's songs reach the song list through its content index, `cdl<N>.pak.xen` and
`cdl<N>_text.pak.xen` (the song lists and each song's props and texts). The game loads one index only: the one whose
number is the highest (`sub_823B0618`, read at each content file's name; `get_latest_content_index_file`). Activision's
packs repeat every earlier pack's songs in their own index (cdl423 to cdl515), but the community's carry their own
songs, so every package below the highest number lost its songs: "El Noa Noa" (1736308228) behind "Guitar Hero World
Tour Missing Exports" (1879813022), which lists World Tour's songs only, so the official track packs' 83 songs were
missing too; the Customs Database (2000000000) lists the songs its makers knew of, and leaves out the rest (El Noa Noa,
"BH2 Missing Exports"' 8).

**Fix.** Before each Play, the launcher merges the index of every package and folder the game reads into one of its own,
`userdata\0000000000000000\41560883\00000002\gxnova-dlc-index\cdl2147483647*.pak.xen` with its manifest
(RecompLauncher's `guitar_hero/dlc_index.*`, `kDlcIndex` in `launcher/game.h`):
- each song list (a source of `gh_songlist`) and its props: the disc's first, then every index's songs, the higher
  number winning a song two indexes define;
- `gh_songlist` itself is left out (the game's sources stay, Clone Hero's and Rock Band's among them); what a package
  changes of a disc source's heading or icon goes to `songlist_sources.txt` in the folder, which the game applies at the
  start (`src/song_sources.cpp`): "BH2 Missing Exports" names the disc's empty "GH 5 2" source "Band Hero 2", with Band
  Hero's icon;
- a list that comes out as the disc's is not written; the texts are those the written lists name; any other item and
  the official packs' `.stat` file come from the highest index.

The Customs Database, on, is merged like any other package. With Gustavo's 147 packages: 25 indexes, a 384 KB index
(the community's database: 288 KB), made in 0.1 s and again only when a package's index or the game's scripts change
(`sources.txt` in the folder). The game keeps the index in `heap_downloads`, 1 MiB on the console and 4 MiB here
(`ghwor_downloads_heap_extra_mb` = 3, `src/game_memory.cpp`): past 4032 KB the launcher writes nothing and the game
loads the highest package's, as before (its log says so).

**A large collection (2026-12-15).** A player's 631 packages (500 with an index; BH2, GH1, GH2, GH3, Aerosmith and
GH6 prototype exports, hundreds of animated customs) merged into a 1008 KB index: past the old 960 KB, so nothing was
written and the game loaded only the highest package's index. The song list showed 6788 songs (of them 6003 the
player's own) against 7356 with a song cache package of theirs as the highest index. With that package added the
launcher's merge had the same 751 songs, so it already holds the cache's. With the larger heap the merged index is
written; not yet tried with that player's packages. Turn off: `ghwor_downloads_heap_extra_mb = 0` (the launcher then must not write past 960 KB).

**Checked:** the launcher's index was byte for byte the prototype's (`local_docs/evidence/159_dlc_index/merge_index.py`)
before the sources' headings were added. Gustavo's game, with the Customs Database off: El Noa Noa and BH2's 8 songs in
Quickplay+, the "Band Hero 2" source, Clone Hero's songs still there.

**Turning it off.** `kDlcIndex = false` in `launcher/game.h`, and delete the `gxnova-dlc-index` folder.

## The downloaded songs told apart by their game: the Setlist Manager (launcher next, 2026-12-22)

By Jazzverso, who wrote the first version. The community's packages bring the songs of many games (Guitar Hero II's,
On Tour's, their own) as downloads of this one, so the song list has them all under one source, `gh6_dlc`. In **DLC >
Setlist Manager** the player says which game a folder's or a package's songs come from, and each game becomes a source
of the song list, with a heading of its own.

- **What the player chose** is in `custom-sources\` beside the `00000002` folder: `custom_sources.txt` (each source's
  crc, list, props, icon and name) and `custom_source_songs.txt` (each song's source), in the format of the first
  version. It is kept by song, so a package switched off or moved loses nothing.
- **The songs of a package**, as the game itself looks for them: one it has the music of, `a<name>_1.fsb`; the name is
  in the song's props, in some package's content index (`setlists.*`, `SurveySetlists`). Only the songs of
  `gh6_dlc_songlist` can be moved.
- **The content index** (above) takes those songs out of `gh6_dlc_songlist` and its props, into a list and props of
  their source's (`custom_src_<crc>_songlist`, `custom_src_<crc>_props`), and names the sources in
  `songlist_sources.txt`. It is made again when what the player chose changes.
- **The game** adds the sources to `gh_songlist` at the start (`AddSources` in `src/song_sources.cpp`), each with an
  empty list and props of its own until the index is loaded (`sub_821E2438` reads a source's list without looking
  whether it is there), a reference to its props in `download_songlist_props`, and the rest as `gh6_dlc` has it: its
  `encryption_type` is how the game knows to decrypt the songs' audio.

Why the lists are in the index and not moved in the game's memory: the game unloads the index and loads it again each
time it looks for downloads (`Downloads_EnumContent`), which would leave the moved props pointing at freed memory and
bring the songs back twice.

**Checked** with 155 packages and folders: 87 songs in 18 of them, all found; with 22 moved to four sources, every song
once, its props the same, the other lists and the texts the same; with none moved, the index byte for byte as before.

**Turning it off.** Remove the setlists on the page (or the `custom-sources` folder); for good, `kSetlistManager =
false` in `launcher/game.h`.

## Community songs with events the game does not have (2026-12-14)

**Symptom.** In "El Noa Noa" the band turned into black figures before a lit stage for the rest of the song, and the
bassist kept miming without his bass after singing a verse.

**Cause.** The song's events: `scene_swap` with seven scene names of its own (WoR's script knows
the Rush venue's six; for another name it asserts, a no-op in the retail build, and sets the stage's viewport without a
mask, which leaves the band unlit: the console does the same), and `BandManager_ShowInstrument`, a name no game has
(the games' is `BandManager_UnhideInstrument`). The game also drops a song's event that is not in its list of valid ones
(`g_valid_script_events`, 86 names).

**Fix.** `scene_swap_do` returns on a name it does not know, and `BandManager_ShowInstrument` is a script of ours that
calls WoR's (`src/imported_scripts.cpp`), added to the valid events (`src/imported_characters.cpp`), both with or
without anything imported. Gustavo's game: the band lit and the bass back.

## World Tour's songs, grey and "Update required" (2026-12-22)

**Symptom.** A player's Death Magnetic was in the list, grey, and the game asked for an update when one of its songs was
chosen. The same with any of World Tour's 158 downloaded songs.

**Cause.** The game plays a downloaded song when its content has `a<song>_1.fsb` (the music) and `b<song>_song.pak` (the
chart in the newer format; `MusicStoreSongDownloadedAndPatched`). World Tour's packages carry the chart in World Tour's
format only. Activision gave the newer ones of 152 songs in a free package, the "Guitar Hero World Tour DLC Patch", and
the community's "Guitar Hero Hendrix DLC Patch" has the other six.

**Fix.** After the DLC folder is read, the launcher looks for songs with their music and no chart, in what the game would
read. When there are any, a window names the missing package and offers to look again once it is in the folder, to turn
it on (when it is there, switched off), or to convert the songs from the player's own packages
(`recomp_launcher/modules/guitar_hero/dlc_charts.cpp`). The converted charts go into a content folder of ours,
`00000002\gxnova-dlc-charts`, with its manifest; the music stays in the player's packages. A chart of an official package
always wins: ours of that song is deleted when one appears.

- The converter is the disc import's (World Tour's format again). What the official package has otherwise is applied from
  a table of numbers (`song_official_ghwt_dlc.bin`: Activision's edits of the notes, the second pedal's kicks of 24
  songs, the vocals' star power, the bands' moments), over the player's own chart; it has none of the game's data.
- The band's clips are the originals' where the song brings them (102 clips in 21 songs). The official package keeps them
  as events that nothing plays.

**Checked by code, not yet in the game:** 158 of 158 converted, in about 11 s and 411 MB. The `.note` file is byte for byte
the official one in 152; in the six Hendrix songs its 46 sections are the same, in another order.

**Turning it off.** "Remove" on the DLC page's notice deletes the converted charts; `kDlcCharts = false` in
`launcher/game.h` takes the whole feature out.

## More than about 700 songs in one song index: a crash while it loads (2026-11-21, Felipe Mayer's PR #14)

A `cdl*_text.pak.xen` defines its songs' metadata (`gh6_dlc_songlist` and its props), and the game keeps every such
value in fixed-size tables. Onyx's song cache (`ghwor_custom_cache`) and, since the launcher's content index (above) is
written for large collections, that index too, crashed the game seconds after the content listing once they held more
than about 700 songs: "write of guest 0x00000000", lr 0x822A9880 (a cache of 1746 songs, every start).

Two fixed sizes run out, one after the other (`src/script_pools.cpp` has the details):

- A script hash table out of nodes. `sub_822A9878` takes the free list's head without a check; the tables hold 2148
  nodes. `GHWoRHashPoolHook` gives an empty list 4096 more from the system heap (four tables grew once each).
- The pool the values are copied into, 6400 items of 204 bytes, which cannot grow later. `GHWoRPoolCreateHook` builds
  the pools of `ghwor.pool_counts` bigger (never one built in memory it is given, the small pools' shared region): by
  default the 204-byte one with 20000 items and a 12-byte one with 60000,
  about 5 MB more of the game's heap. Much bigger is not better (100000 items: a song never finished loading).

Checked here (2026-12-15) with the launcher's index made 1750 songs long: without the hooks, the crash above; with
them, the game loads it and reaches the menu, with the log lines `[script pools] pool ... : 20000 items of 204 bytes`
and four `hash table ... out of nodes`. `ghwor.hash_pool_grow = false` and `ghwor.pool_counts = ""` are the
console's sizes. A pool that runs out is logged once (`[script pools] pool ... ran out`).

## Turning it off

Turn the package (or its game's group) off on the DLC page. Without a DLC folder chosen, the game's list is not
written and the game reads only what is extracted into `00000002`. `kHasDlcPage` in `launcher/game.h` hides the page;
`kDlcMode = kInstall` brings back the page that extracts the packages.
