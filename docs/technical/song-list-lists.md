# The song list: the player's own lists

**What.** Sorted by source, the songs of the player's own sources (Clone Hero, Rock Band) are under a red row for each
playlist, the launcher's: as in Clone Hero, the first folder inside the one the player chose ("Anti Hero 2") or
song.ini's `playlist`, and the folders inside it (or `sub_playlist`), named by the last one ("Tier 01 - Djent Hero
Returns!"; a playlist's own songs beside the ones inside it, "<playlist> / Sin lista"; two of one name "(1)", "(2)").
A playlist's songs go in their charter's order (`playlist_track`), those without a number after them by title. The bar
at the top says "Clone Hero / <playlist>". In Y's menu (jump) Clone Hero and Rock Band open their playlists; with more
than 50, the menu goes by levels as the launcher shows them (a playlist with others inside opens them, one with songs
only jumps), pages of 50 only for a level that has more; B goes one level up. The game's
fonts have no square or curly brackets: "[AH2]" shows as "(AH2)". Other sorts are as the game has them.

**How.** `src/song_lists.cpp`, `hooks/song_lists.toml`, and script changes in `src/imported_scripts.cpp`
(`songlist_update_sticky_header`, `songlist_options_create_menu_options`, `ui_destroy_songlist_options`, our
`ghwor_song_lists_*`):
- the launcher writes each song's playlist (`list=`) and number (`track=`) in `userdata\clonehero\library.txt`; a library
  of an earlier launcher keeps its folders' lists until the launcher opens (it reads the folders again by itself);
- the sort's compare (`sub_820F9900`) puts two of our songs of one source in their lists' order, and two of one list in
  the charter's;
- the header list (`sub_82115DE0`) reads our song's source text as its list's short code, so there is a header for each
  list (its name and title added by the game's own override call); the page's rows (`sub_82115460`) put the source's
  row and the list's row before a list's first song; the jump's seek (`sub_820F9D30`) lands on a list's first song.
- The game gives its header list room for one page (~16) and a page room for 32 rows, and writes past both without
  making more: with hundreds of lists that wrote over the script pools (crashes at the next load). Both rooms are made
  larger (the lists and a margin; 128 rows).
- Scrolling past a header moves the list's index over one header while the menu's focus passes every row it cannot
  focus: past a source's row and its list's row the index stayed on a header, and choosing the song showed "this song
  requires the free update". `songlist_scroll_down` / `_up` pass every header together (4 at most).

**Turning it off.** `ghwor.song_lists = false`: one row for each source, as on the console.
