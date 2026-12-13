# The song list's search

**What.** In Quickplay+, blue in the song list opens a panel: search by song (first), artist, album, charter or genre;
then the keyboard. The list keeps the songs whose field has every word typed (case and accents aside), in its sort and
with its headers; "N TEMAS" counts them and Y's menu shows only the sources and lists with matches. No match: the
panel says so and the list stays as it was. Blue with a search on takes it out; the list after a song has none (the
list keeps its filter between lists, so a new list takes our condition out of it). Every
song of the list is searched (disc, downloaded, imported and the player's own); only the player's own songs have a
charter, and a song has an album only when its data names one. With fewer than 10 matches the game shows no headers and
no jump (its own rule).

**How.** `src/song_search.cpp`, `hooks/song_search.toml`; the scripts in `src/imported_scripts.cpp`
(`ghwor_song_search_*`, `songlist_create_default_user_control_helpers`, `songlist_options_setup_menu`,
`songlist_options_create_menu_options`, `songlist_create`); the texts in the game's language
(`$ghwor_song_search_texts`, `src/imported_characters.cpp`). The filter is a condition of ours in the list's
filterspec, answered in C++ (`sub_823EB128`): the game's own `union_list` compares a song with each value in turn,
which is quadratic with thousands of songs. `$ghwor_song_search_count` counts the matches before the filter is set.

**The keyboard froze the game** (found with the search, 2026-12-13): the SDK's on-screen keyboard read the controllers on
the UI thread while the game, reading them too, held the input lock and waited for the UI thread to pump SDL's events;
each waited for the other. SDK change next-3: the keyboard's read never waits for that lock (the last state given
again while it is held).
