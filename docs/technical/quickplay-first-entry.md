# The game ending when Quickplay+ is chosen the first time

**Status: fixed (2026-12-14), built; the reporting player's test to come.** The patched script was checked
without the game: every game script we change compiles again (`creator_scripts_test`, `local_docs/156`). It has not
been run in the game yet.

## Symptom

With imported characters switched on, the game can end the first time a profile chooses Quickplay+ in the main
menu. The log shows a crash in the main thread a few seconds after the main menu:

```
[CRASH] guest thread 00000006 lr=82581DD8
unhandled title write of 0x00000000, guest address 0x00000000
```

It comes back at each try. Going into Quest first and changing to Quickplay+ in the band lobby avoids it.

## Cause

The first time a profile chooses Quickplay+, the game opens the character selection screen before the band lobby.
`main_menu_select_quickplay` reads `quickplay_did_first_time_in`, and only `choose_character_to_play` sets that tag,
when the player picks a character on that screen. Quest goes straight to the band lobby, and so does a change of mode
inside the lobby.

That screen is the Rocker Creator's (`ui_create_character_selection`) without `from_main_menu`. It lists every profile
`display_character_logic` lets through, one row each. Our patch listed the imported characters by game only in the
Rocker Creator. From Quickplay+ the list stayed the game's flat list, and every imported profile passed its filter:
each look, and also the hidden variants for a song's band and a kit. In the report that was 94 imported profiles:
28 looks, 13 kit variants and 53 song variants.

Each row is a `character_selection_item`, which holds one `WindowElement`. The game has 96 of them for the whole
interface, in a fixed pool (`sub_8258F488`). When the pool is empty, the element's constructor (`sub_82581E00`) keeps
a null rectangle without checking it. The next update of that element (`sub_82581D00`) writes through it, and the
game ends.

The Rocker Creator's crash with 188 characters on one level (`docs/technical/imported-characters-room.md`) was the same pool.

## Fix

`src/imported_scripts.cpp` (`kCreatorList`, patched into `ui_create_character_selection`): without `from_main_menu`,
the list goes through `imported_remove_from_list` first. That is the same filter as the lobby's GH WoR list. The
screen then shows the game's own characters and the created rockers, as on the console. An imported character is
chosen afterwards in the band lobby's "Elige un rockero", by game.

## Before the fix

In the launcher, switch the imported characters off. Choose Quickplay+ once and pick a character, which sets the tag
for good. Then switch the imported characters on again.

## How to turn it off

The change has no switch of its own. It applies when there are imported characters. With
`ghwor_imported_characters = false` there are none.
