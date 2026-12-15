// This game's own texts (game.h): the first run's screens and the Instruments and gamepad page in the game's spirit
// (GH Van Halen's, from its mockup), the Game page's switches, where the game shows its DLC, and the guitar's and the
// drums' functions on the Keyboard and Gamepad pages, in the launcher's languages (English, German, French, Spanish,
// Italian).

#include "game.h"

#include "settings.h"

namespace launcher::game {

const GameTexts& GameTextsFor(uint32_t language) {
  static const GameTexts kEnglish{
      .welcome_title = "Welcome backstage",
      .welcome_text = "Before you hit the stage, the game has to be installed. The launcher extracts its files from "
                      "your Xbox 360 ISO; you only have to do this once.",
      .toggles = {
          "Bloom", "The glow around lights and bright surfaces.",
          "Color correction", "Each venue's look; off turns the grain off too.",
          "Film grain", "The grain over the image. Needs the color correction.",
          "Vignette", "Darker corners, where a venue turns it on.",
          "Venue at the full frame rate", "The venue and the band drawn in every frame, not every other one.",
          "Screen effects before the upscaler", "Faster: the glow and the blur a little softer.",
          "Even frame times with DLSS", "DLSS's work moved to the next frame; the venue shows a pair of frames later.",
          "Skip the intro videos", "The logos end once loaded; no intro movie.",
          "Game debug menu", "Neversoft's debug menu in the main menu and the pause menu.",
          "Whammy sound effect", "The whammy bar bends the pitch of your sustained notes.",
          "World Tour's Star Power sound", "Star Power with World Tour's echo and reverb.",
          "Crowd", "The audience in front of the stage during songs.",
          "Lower the track on a miss", "Your part quieter after a miss, as on the console.",
          "Notes at the console's speed", "The notes reach the strike line as fast as at 100 %.",
          "Hit burst", "Flames and sparks on the strike line when you hit a note.",
          "Star Power burst", "The blue burst on a hit while your Star Power is on.",
          "Sustain sparks", "The sparks on the strike line while you hold a long note.",
          "Open note and kick wave", "The wave across the highway on an open note or a kick.",
          "Imported venues' encore animation", "Their encore at the first song, as in their own game.",
          "Lyrics on screen (karaoke)", "The song's lyrics while you play an instrument.",
      },
      .toggle_help = {
          "The halo of light around the stage's lights, the pyrotechnics and the brightest surfaces. Off, the image is sharper and flatter.",
          "The brightness, contrast and saturation each venue sets, the fades to black and the grey image while the rock meter is red. Off, the colors are the scene's own and the film grain goes off with it: without this pass the grain is far stronger.",
          "A fine moving grain over the image, as on film. It only shows with the color correction on.",
          "Darkens the corners of the image in the venues and moments that use it.",
          "The game draws its 3D scene over two frames: the venue and the crowd in one, the band and the screen effects in the next. So the stage moves at half the frame rate (30 times a second on the console) while the note highway and the HUD use the full rate. On, the whole scene is drawn in every frame: the stage as smooth as the highway, for about twice the work a frame for the processor and the graphics card: at 160 FPS even a fast PC can drop to about 130 in busy songs, while 120 FPS or lower leaves it room. If the frame rate drops, lower it or turn this off.",
          "With DLSS, DLAA, FSR 3.1 or a lower resolution on the 3D scene only, the glow around lights and the blurred backgrounds are drawn before the upscaler, at its input resolution, instead of after it at the screen's. They cost much less on a modest graphics card (an RTX A2000 at 4K with DLSS Performance went from 113 to 130 frames per second) and look a little softer, as the upscaler enlarges them with the rest of the image. Otherwise it changes nothing.",
          "The game draws the venue over two frames, and DLSS falls in the second, so a long frame follows a short one. With this on, DLSS runs at the start of the next frame: both frames take about the same time and the motion looks steadier. The venue, the crowd and the band show a pair of frames later (17 ms at 120 FPS); the note highway and the HUD are not delayed. Only with DLSS upscaling (not with DLAA), and not with frame generation or with \"Venue at the full frame rate\" on.",
          "At each start the game shows its logos while it loads, then its intro movie. With this on, the logos end as soon as the game has loaded and the intro movie is not played: the autosave notice and the main menu come right away.",
          "Adds a \"(debug menu)\" item to the main menu and a Debug Menu item to the pause menu: the menu the game's developers used (Unlock All, Skip Into Song, Change Venue, Show Song Time, Play Credits, Add 100 Quickplay Stars, ...). Its texts are in English, some items do nothing without the developers' tools, and Unlock All and Add 100 Quickplay Stars change your save as playing does.",
          "On, as on the console, moving the whammy bar on a sustained note bends your instrument's pitch. Off, the note keeps its pitch; the whammy bar still wobbles the note on the highway and still fills Star Power on Star Power notes.",
          "In Guitar Hero World Tour, Star Power sent your instrument through an echo timed to the song, a reverb and a high pass, set for each instrument and for one player or several, until Star Power ended. Warriors of Rock kept those settings but only raises the venue's reverb. With this on, Star Power sounds as in World Tour; the band, the crowd and the vocals do not change.",
          "Off, the crowd is hidden during songs by the game's own Soundcheck cheat: the venue, the band and the lights stay, and so does the crowd's cheering.",
          "On, as on the console, a missed note or a strum without one lowers your instrument's track until you hit a note again; the volume under it says how much is left (0 % silences it). Off, your track never changes.",
          "With a perspective other than 100 %, the notes take the same time to cross the highway, so they reach the strike line slower below 100 % (about a fifth slower at 75 %) and faster above it. On, the time on the highway changes with the perspective so they reach it at the console's speed: below 100 % each note shows for less time (on Expert 1.18 s instead of 1.5 at 75 %; a longer highway gives it back), above 100 % for longer. The game's Hyperspeed works on top of it as usual. With two or more players their highways' own perspectives make the notes a little faster than on the console (4-7 % at 75 %). Off, the console's times.",
          "On, as on the console, every note you hit bursts into flames and sparks on the strike line. Off, the note simply disappears and the strike line stays calmer. Star Power's blue burst has a switch of its own.",
          "On, as on the console, while your Star Power is on every hit bursts in blue on the strike line. Off, hits show no burst during Star Power; the highway still turns blue.",
          "On, as on the console, sparks fly from the strike line for as long as you hold a sustained note, and a bass's open sustains glow across the highway. Off, neither shows; the note, its points and the whammy do not change.",
          "On, as on the console, hitting an open note (or a kick on the drums) sends a wave of light across the strike line. Off, the wave is not drawn.",
          "The venues imported from GH5 and Band Hero play their encore stage's animation, with its sound, at their first song, as in their own game's career: the stage changes in front of you before the song starts. Off, the stage is already as after the encore from the first song and the song starts with the usual short intro; the encore's sound is not played.",
          "The song's lyrics on screen while you play guitar, bass or drums, as in Clone Hero: the current line and the next, with no microphone and no score. It is the game's own lyrics-only display, which its release never switched on. Not shown with a singer in the band, with four players, or for your own songs (Clone Hero, Rock Band).",
      },
      .choices = {
          "Highway scale", "The note highway's size.",
          "Highway width", "Narrower or wider, at the same height.",
          "Highway length", "Notes seen earlier, from further away.",
          "Highway perspective", "How tilted the highway looks: flatter or steeper.",
          "Highway style", "The look of the highway behind the notes.",
          "Highway opacity", "How much of the venue shows through the highway.",
          "Instrument volume on a miss", "How loud your part stays when you miss a note.",
          "Lyrics size", "How big the lyrics on screen are.",
          "Sustain drop leniency", "How long a long note forgives letting go of its fret.",
          "Depth of field strength", "How much the background is blurred; 0 % turns it off.",
          "Motion blur strength", "How long its streaks are; 0 % turns it off.",
          "Preset", "Default is Warriors of Rock's own; Casual and Precise are YARG's.",
          "Hit window", "Where a note's window is, and how big.",
          "Window size", "Early and late together: Fixed's size, or YARG's largest.",
          "Smallest window", "YARG's window between the closest notes.",
          "Early share", "How much of the window comes before the note.",
          "Strum leniency", "How long a strum waits for its frets.",
          "Strum leniency with no note", "How long a strum waits for a note to reach the window.",
          "Unmatched strum is an overstrum", "A strum that hits nothing breaks your streak.",
          "HOPO leniency", "How long after a HOPO or tap a strum is forgiven.",
          "Anti-ghosting", "A wrong fret before a HOPO makes it need a strum.",
          "Infinite front-end", "HOPOs and taps fretted early count as they reach the window.",
      },
      .choice_help = {
          "Makes the note highway smaller or larger, all of it in proportion, toward the bottom of the screen: the gems, the sidebars, the rock meter and the Star Power meter with it. The smaller it is, the more of the stage shows around it and the slower the notes look: they take the same time over a shorter highway. It applies to every player; with two or more, the game's own shrinking comes on top. 100 % is the console's size.",
          "Makes the highway narrower or wider without making it shorter. The gems, the buttons, the sustains, the strings and the strike line's effects shrink or grow evenly with it, so they keep their shape, and the rails move in or out with its edges. The rock meter and the Star Power meter keep their size. It applies to every player, on top of the scale. 100 % is the console's width.",
          "Shows each note that much earlier, as in Clone Hero: the console's highway continues beyond its far end in its own perspective, so it gets a little taller and the extra notes come from further away, while every note still reaches the strike line at the same speed. On Expert a note normally shows 1.5 s before you play it; at 150 %, 2.25 s. The timing to hit the notes does not change. It applies to every player. With a flatter perspective the longer part takes more of the screen. 100 % is the console's highway.",
          "The highway's perspective, as if the camera looked from higher (below 100 %: the far end wider and its notes larger, more of the highway easy to read) or lower (above 100 %: the far end narrower and more compressed). The notes take the same time to cross the highway, so below 100 % they move slower near the strike line (about a fifth slower at 75 %) and above 100 % faster: the switch under it keeps the console's speed, or the game's Hyperspeed makes up for it. The length above continues the same perspective. 100 % is the console's.",
          "Dark is the community's black highway: the highway's picture turned black, so the gems, the sustains and the lines stand out against it.",
          "Below 100 % the venue shows through the note highway: the notes, the lines and the sidebars stay solid. 100 % is the console's opaque highway.",
          "When you miss a note or strum without one, the game mutes your instrument's track until you hit a note again. Here you choose how much of it stays: 0 % mutes it as on the console, 50 % halves it, 100 % keeps it as it was. Guitar and bass; with two players on the same part (they share its track) only 100 % changes it. The drums are not changed.",
          "The size of the lyrics on screen: very small (50 %), small (75 %), normal (100 %, the game's own size) or large (125 %). They stay centered and the same distance from the top of the screen.",
          "As in Clone Hero: when you let go of a long note's fret, the note goes on for this long as if you still held it. Let go a moment early to reach the next note, or lift a finger for an instant, and the sustain is not dropped; press the fret again within it and the sustain goes on; if the note ends within it, it counts as held to the end. While it forgives, the note keeps scoring as if held (at most this long each time). Off, as on the console, a sustain ends the moment you let go.",
          "Blurs the background in some camera shots and behind the menus and the pause menu, as a camera's lens does. How much of the blurred copy is mixed into what is out of focus. 100 % is the console's; 75, 50 and 25 % mix in less of it, so the background stays sharper. The point in focus stays where each camera shot puts it. At 0 % it is off: everything stays sharp.",
          "Smears the 3D scene along the camera's moves and the band's fast moves, as a camera's shutter does; not at camera cuts. The length of the motion blur's streaks: 100 % is the game's own. Above 60 FPS the stage moves less from one frame to the next, so the streaks are shorter than on the console; 150 % or 200 % brings them closer at 120 FPS or more. Very long streaks may show as separate copies of what moves. At 0 % it is off: the scene stays sharp in motion and the graphics card skips the pass that measures the movement.",
          "How the game judges guitar and bass notes. Default is Warriors of Rock's own with one fault fixed: on the console a note's window, made smaller when notes are close together, could close before the note reached the strike line; here it stays around the note. Casual (YARG's Casual) keeps the game's whole window between close notes too and forgives more: a longer strum leniency, a strum after a HOPO ignored, and the infinite front-end. Precise (YARG's Precision) narrows the window from 120 ms to as little as 40 ms between close notes, and makes ghost frets and unmatched strums count against you. Custom lets you set each row below, starting from the preset you had.",
          "WoR, centered: the game's own sizes (116 ms early, 100 ms late, smaller between close notes) placed around the note. WoR (console): exactly as on the console, where a window made smaller could close before the note. WoR, whole: 116 ms early and 100 ms late, never smaller. Fixed: the size below, split by the early share. Dynamic (YARG): YARG's window, the size below between notes far apart, down to the smallest window between the closest ones.",
          "The whole window, early and late together, in milliseconds: YARG's 140 ms is 70 before the note and 70 after (with a 50 % early share). With Fixed it is the window's size, with Dynamic (YARG) its largest. The WoR windows do not use it.",
          "With Dynamic (YARG), the window's size between the closest notes; it grows toward the window size as the notes get further apart. The other windows do not use it.",
          "How much of a Fixed or Dynamic (YARG) window comes before the note: 50 % splits it evenly, more lets you play earlier. The WoR windows do not use it.",
          "When you strum with a note in the window, the game waits this long for the right frets: a strum a moment before you finish a chord still hits it. Warriors of Rock's own is 34 ms.",
          "On the console a strum with no note in the window is an overstrum at once (0 ms). With a leniency, a strum that early waits this long for the note to enter the window, and hits it if your frets are right.",
          "On the console a strum that waited for its frets and hit nothing just expires, with no penalty; only a strum with no note in the window is an overstrum. On, as in YARG, it breaks your streak as an overstrum does.",
          "After you hit a HOPO or a tap without strumming, the first strum within this time is never an overstrum, as in YARG; if its frets match the next note, it still hits it. When you hit the note early, the time counts from its own beat. Warriors of Rock's own, always kept, only ignores a strum of the same frets, for what is left of that note's window.",
          "As in YARG: pressing a wrong fret, higher than the ones you held, while a HOPO or a tap is in the window (a ghost) makes that note need a strum: you can no longer hammer it on. Letting a fret go is never a ghost. Off, as on the console, wrong frets cost nothing.",
          "As in Clone Hero and YARG: hold the fret of a hammer-on, pull-off or tap note before it reaches the strike line and it counts as soon as it enters the hit window, without pressing it again at the right moment. The rest is the game's own: a hammer-on still needs the note before it hit, a strummed note still needs its strum, and a missed note or a strum without a note clears it, so after a miss you fret again. Only the first note in the window is hit this way, as in YARG: frets held for a later note wait until the notes before it are played. Off, as on the console, the fret must be pressed while the note is inside the window.",
      },
      .choice_values = {{{}, {}, {}, {}, {"Original", "Dark"}, {}, {"Muted"}, {"Very small", "Small", "Normal", "Large"}, {"Off"}, {"0 % (off)"}, {"0 % (off)"}, {"Default (WoR)", "Casual", "Precise", "Custom"}, {"WoR, centered", "WoR (console)", "WoR, whole", "Fixed", "Dynamic (YARG)"}, {}, {}, {}, {}, {}, {"Off", "On"}, {"WoR's"}, {"Off", "On"}, {"Off", "On"}}},
      .done_title = "The stage is yours!",
      .done_text = "The game was installed. Go play now, or first review the display, graphics and instrument settings; "
                   "you can always change them in the launcher.",
      .dlc_where = "The game lists the songs in Quickplay+'s song list.",
      .extracting_title = "Tuning up the stage",
      .extracting_text = "The game is being extracted. It can take a few minutes; do not close the launcher.",
      .keyboard_tap_title = "Strum when a fret is pressed",
      .keyboard_tap_hint = "Each fret key strums as you press it; frets pressed within 20 ms of each other are one chord, one strum.",
      .part_instrument = "Guitar",
      .part_vocals = "Vocals",
      .preset_values = {"Shrinks with the gaps"},
  };
  static const GameTexts kGerman{
      .welcome_title = "Willkommen im Backstage",
      .welcome_text = "Bevor es auf die Bühne geht, muss das Spiel installiert werden. Der Launcher entpackt die Dateien "
                      "aus deinem Xbox-360-ISO; das musst du nur einmal tun.",
      .toggles = {
          "Bloom", "Das Leuchten um Lichter und helle Flächen.",
          "Farbkorrektur", "Der Look jedes Ortes; aus schaltet auch die Körnung aus.",
          "Filmkörnung", "Die Körnung über dem Bild. Braucht die Farbkorrektur.",
          "Vignette", "Dunklere Ecken, wo ein Ort sie einschaltet.",
          "Bühne mit voller Bildrate", "Bühne und Band in jedem Bild statt in jedem zweiten.",
          "Bildeffekte vor der Hochskalierung", "Schneller: Leuchten und Unschärfe etwas weicher.",
          "Gleichmäßige Bildzeiten mit DLSS", "Die Arbeit von DLSS rückt ins nächste Bild; die Bühne erscheint ein Bildpaar später.",
          "Intro-Videos überspringen", "Die Logos enden nach dem Laden; kein Intro-Film.",
          "Debug-Menü des Spiels", "Das Debug-Menü von Neversoft im Hauptmenü und im Pausenmenü.",
          "Whammy-Klangeffekt", "Der Whammy-Hebel verbiegt die Tonhöhe gehaltener Noten.",
          "Star-Power-Klang aus World Tour", "Star Power mit dem Echo und dem Hall aus World Tour.",
          "Publikum", "Die Zuschauer vor der Bühne während der Songs.",
          "Spur bei Fehlern leiser", "Dein Part nach einem Fehler leiser, wie auf der Konsole.",
          "Noten im Tempo der Konsole", "Die Noten erreichen die Schlaglinie so schnell wie bei 100 %.",
          "Treffer-Explosion", "Flammen und Funken an der Schlaglinie, wenn du eine Note triffst.",
          "Star-Power-Explosion", "Die blaue Explosion bei einem Treffer während Star Power.",
          "Sustain-Funken", "Die Funken an der Schlaglinie, solange du eine lange Note hältst.",
          "Welle bei offenen Noten und Bassdrum", "Die Welle über den Highway bei einer offenen Note oder der Bassdrum.",
          "Zugabe-Animation importierter Bühnen", "Ihre Zugabe beim ersten Song, wie in ihrem eigenen Spiel.",
          "Liedtext auf dem Bildschirm (Karaoke)", "Der Text des Songs, während du ein Instrument spielst.",
      },
      .toggle_help = {
          "Der Lichtschein um die Bühnenlichter, die Pyrotechnik und die hellsten Flächen. Aus wirkt das Bild schärfer und flacher.",
          "Helligkeit, Kontrast und Sättigung jedes Auftrittsortes, die Abblenden ins Schwarze und das graue Bild, solange die Rock-Anzeige rot ist. Aus zeigt die eigenen Farben der Szene, und die Filmkörnung geht mit aus: ohne diesen Durchgang ist sie viel stärker.",
          "Eine feine, bewegte Körnung über dem Bild, wie bei Film. Nur mit eingeschalteter Farbkorrektur sichtbar.",
          "Dunkelt die Bildecken an den Orten und in den Momenten ab, die sie verwenden.",
          "Das Spiel zeichnet seine 3D-Szene über zwei Bilder: den Auftrittsort und das Publikum in einem, die Band und die Bildeffekte im nächsten. So bewegt sich die Bühne mit der halben Bildrate (auf der Konsole 30-mal pro Sekunde), während Notenbahn und HUD die volle nutzen. Eingeschaltet wird die ganze Szene in jedem Bild gezeichnet: die Bühne so flüssig wie die Notenbahn, für etwa die doppelte Arbeit pro Bild für Prozessor und Grafikkarte: Bei 160 FPS kann selbst ein schneller PC in vollen Songs auf etwa 130 fallen, bei 120 FPS oder weniger bleibt Luft. Sinkt die Bildrate, senke sie oder schalte es aus.",
          "Mit DLSS, DLAA, FSR 3.1 oder einer niedrigeren Auflösung nur für die 3D-Szene werden der Lichtschein um die Lichter und die unscharfen Hintergründe vor der Hochskalierung gezeichnet, in deren Eingangsauflösung statt danach in der des Bildschirms. Auf einer einfacheren Grafikkarte kosten sie so viel weniger (eine RTX A2000 in 4K mit DLSS auf Leistung kam von 113 auf 130 Bilder pro Sekunde) und wirken etwas weicher, da die Hochskalierung sie mit dem Rest des Bildes vergrößert. Sonst ändert sich nichts.",
          "Das Spiel zeichnet die Bühne über zwei Bilder, und DLSS fällt ins zweite, sodass auf ein kurzes Bild ein langes folgt. Eingeschaltet läuft DLSS zu Beginn des nächsten Bildes: Beide Bilder dauern etwa gleich lang, und die Bewegung wirkt gleichmäßiger. Auftrittsort, Publikum und Band erscheinen ein Bildpaar später (17 ms bei 120 FPS); Notenbahn und HUD werden nicht verzögert. Nur mit der Hochskalierung von DLSS (nicht mit DLAA), und nicht mit Bildgenerierung oder mit eingeschalteter \"Bühne mit voller Bildrate\".",
          "Das Spiel zeigt bei jedem Start seine Logos, während es lädt, und danach seinen Intro-Film. Eingeschaltet enden die Logos, sobald das Spiel geladen ist, und der Intro-Film wird nicht gezeigt: der Hinweis zum automatischen Speichern und das Hauptmenü kommen sofort.",
          "Fügt dem Hauptmenü den Eintrag \"(debug menu)\" und dem Pausenmenü den Eintrag Debug Menu hinzu: das Menü der Entwickler des Spiels (Unlock All, Skip Into Song, Change Venue, Show Song Time, Play Credits, Add 100 Quickplay Stars, ...). Seine Texte sind englisch, manche Einträge tun ohne die Werkzeuge der Entwickler nichts, und Unlock All und Add 100 Quickplay Stars ändern deinen Spielstand wie das Spielen.",
          "An, wie auf der Konsole: Bewegst du den Whammy-Hebel auf einer gehaltenen Note, verbiegt er die Tonhöhe deines Instruments. Aus: Die Note behält ihre Tonhöhe; der Whammy-Hebel lässt die Note auf der Bahn weiter wackeln und füllt auf Star-Power-Noten weiter Star Power.",
          "In Guitar Hero World Tour schickte Star Power dein Instrument durch ein Echo im Takt des Songs, einen Hall und einen Hochpass, eingestellt für jedes Instrument und für einen oder mehrere Spieler, bis Star Power endete. Warriors of Rock behielt diese Einstellungen, verstärkt aber nur den Hall des Auftrittsortes. Eingeschaltet klingt Star Power wie in World Tour; die Band, das Publikum und der Gesang ändern sich nicht.",
          "Aus: Das Publikum wird während der Songs über den Soundcheck-Cheat des Spiels ausgeblendet; Location, Band und Licht bleiben, ebenso der Jubel des Publikums.",
          "An, wie auf der Konsole: Eine verpasste Note oder ein Anschlag ohne Note macht die Spur deines Instruments leiser, bis du wieder eine Note triffst; die Lautstärke darunter sagt, wie viel bleibt (0 % schaltet sie stumm). Aus: Deine Spur ändert sich nie.",
          "Mit einer Perspektive außer 100 % brauchen die Noten gleich lang über die Bahn, erreichen die Schlaglinie also unter 100 % langsamer (bei 75 % etwa ein Fünftel) und über 100 % schneller. Eingeschaltet ändert sich die Zeit auf der Bahn mit der Perspektive, sodass sie sie im Tempo der Konsole erreichen: Unter 100 % ist jede Note kürzer zu sehen (auf Experte bei 75 % 1,18 s statt 1,5; eine längere Bahn gleicht das aus), über 100 % länger. Hyperspeed im Spiel wirkt wie gewohnt zusätzlich. Mit zwei oder mehr Spielern sind die Noten durch die eigenen Perspektiven ihrer Bahnen etwas schneller als auf der Konsole (4-7 % bei 75 %). Aus: die Zeiten der Konsole.",
          "Ein, wie auf der Konsole: jede getroffene Note explodiert an der Schlaglinie in Flammen und Funken. Aus: die Note verschwindet einfach, und die Schlaglinie bleibt ruhiger. Die blaue Explosion während Star Power hat einen eigenen Schalter.",
          "Ein, wie auf der Konsole: solange deine Star Power läuft, explodiert jeder Treffer blau an der Schlaglinie. Aus: während Star Power gibt es keine Explosion; der Highway wird trotzdem blau.",
          "Ein, wie auf der Konsole: solange du eine lange Note hältst, sprühen Funken von der Schlaglinie, und die offenen Sustains des Basses leuchten über den Highway. Aus: beides wird nicht gezeigt; die Note, ihre Punkte und der Whammy-Hebel ändern sich nicht.",
          "Ein, wie auf der Konsole: eine offene Note (oder die Bassdrum am Schlagzeug) schickt eine Lichtwelle über die Schlaglinie. Aus: die Welle wird nicht gezeichnet.",
          "Die aus GH5 und Band Hero importierten Auftrittsorte spielen beim ersten Song die Animation ihrer Zugabe-Bühne mit ihrem Sound, wie in der Karriere ihres Spiels: Die Bühne verwandelt sich vor dir, bevor der Song beginnt. Aus: Die Bühne ist schon ab dem ersten Song wie nach der Zugabe, und der Song beginnt mit dem üblichen kurzen Intro; der Sound der Zugabe wird nicht gespielt.",
          "Der Liedtext auf dem Bildschirm, während du Gitarre, Bass oder Schlagzeug spielst, wie in Clone Hero: die aktuelle Zeile und die nächste, ohne Mikrofon und ohne Wertung. Es ist die Textanzeige des Spiels selbst, die in der veröffentlichten Version nie eingeschaltet war. Nicht mit einem Sänger in der Band, mit vier Spielern oder bei deinen eigenen Songs (Clone Hero, Rock Band).",
      },
      .choices = {
          "Notenbahn-Größe", "Die Größe der Notenbahn.",
          "Notenbahn-Breite", "Schmaler oder breiter, bei gleicher Höhe.",
          "Notenbahn-Länge", "Noten früher sehen, von weiter her.",
          "Notenbahn-Perspektive", "Wie geneigt die Bahn wirkt: flacher oder steiler.",
          "Notenbahn-Stil", "Das Aussehen der Bahn hinter den Noten.",
          "Deckkraft der Notenbahn", "Wie viel von der Location durch die Bahn scheint.",
          "Instrument-Lautstärke bei Fehlern", "Wie laut deine Spur bleibt, wenn du eine Note verpasst.",
          "Textgröße", "Wie groß der Liedtext auf dem Bildschirm ist.",
          "Toleranz beim Loslassen langer Noten", "Wie lange eine lange Note das Loslassen ihres Bundes verzeiht.",
          "Stärke der Tiefenschärfe", "Wie stark der Hintergrund verschwimmt; 0 % schaltet sie aus.",
          "Stärke der Bewegungsunschärfe", "Wie lang ihre Schlieren sind; 0 % schaltet sie aus.",
          "Profil", "Standard ist das von Warriors of Rock; Locker und Präzise sind die von YARG.",
          "Trefferfenster", "Wo das Fenster einer Note liegt und wie groß es ist.",
          "Fenstergröße", "Früh und spät zusammen: die feste Größe oder YARGs größte.",
          "Kleinstes Fenster", "YARGs Fenster zwischen den dichtesten Noten.",
          "Früher Anteil", "Wie viel des Fensters vor der Note liegt.",
          "Anschlag-Toleranz", "Wie lange ein Anschlag auf seine Bünde wartet.",
          "Anschlag-Toleranz ohne Note", "Wie lange ein Anschlag wartet, bis eine Note ins Fenster kommt.",
          "Fehlanschlag zählt als Overstrum", "Ein Anschlag, der nichts trifft, beendet deine Serie.",
          "HOPO-Toleranz", "Wie lange nach einem HOPO oder Tap ein Anschlag verziehen wird.",
          "Anti-Ghosting", "Ein falscher Bund vor einem HOPO verlangt einen Anschlag.",
          "Unendliches Front-End", "Früh gegriffene HOPOs und Taps zählen, sobald sie ins Fenster kommen.",
      },
      .choice_help = {
          "Macht die Notenbahn kleiner oder größer, alles im gleichen Verhältnis, zum unteren Bildschirmrand hin: Noten, Seitenleisten, Rock-Meter und Star-Power-Anzeige mit ihr. Je kleiner sie ist, desto mehr ist von der Bühne zu sehen und desto langsamer wirken die Noten: Sie brauchen für eine kürzere Bahn dieselbe Zeit. Gilt für alle Spieler; bei zwei oder mehr kommt die Verkleinerung des Spiels hinzu. 100 % ist die Größe der Konsole.",
          "Macht die Notenbahn schmaler oder breiter, ohne sie zu kürzen. Noten, Knöpfe, gehaltene Noten, Saiten und die Effekte an der Schlaglinie werden gleichmäßig mit ihr kleiner oder größer und behalten ihre Form, und die Seitenleisten rücken mit den Rändern nach innen oder außen. Rock-Meter und Star-Power-Anzeige behalten ihre Größe. Gilt für alle Spieler, zusätzlich zur Größe. 100 % ist die Breite der Konsole.",
          "Zeigt jede Note entsprechend früher, wie in Clone Hero: Die Notenbahn der Konsole setzt sich über ihr fernes Ende hinaus in ihrer eigenen Perspektive fort, wird dadurch etwas höher, und die zusätzlichen Noten kommen von weiter her, während jede Note die Schlaglinie mit derselben Geschwindigkeit erreicht. Auf Experte erscheint eine Note normalerweise 1,5 s, bevor du sie spielst; bei 150 % 2,25 s. Das Timing zum Treffen der Noten ändert sich nicht. Gilt für alle Spieler. Mit einer flacheren Perspektive nimmt der längere Teil mehr vom Bildschirm ein. 100 % ist die Notenbahn der Konsole.",
          "Die Perspektive der Notenbahn, als blicke die Kamera von höher (unter 100 %: das ferne Ende breiter, seine Noten größer, mehr von der Bahn gut lesbar) oder von tiefer (über 100 %: das ferne Ende schmaler und gestauchter). Die Noten brauchen gleich lang über die Bahn, daher bewegen sie sich unter 100 % nahe der Schlaglinie langsamer (bei 75 % etwa ein Fünftel) und über 100 % schneller: Der Schalter darunter behält das Tempo der Konsole, oder Hyperspeed im Spiel gleicht das aus. Die Länge oben setzt dieselbe Perspektive fort. 100 % ist die der Konsole.",
          "Dunkel ist die schwarze Notenbahn der Community: Das Bild der Bahn wird schwarz, sodass Noten, gehaltene Noten und Linien hervorstechen.",
          "Unter 100 % scheint die Location durch die Notenbahn: Noten, Linien und Seitenleisten bleiben deckend. 100 % ist die deckende Bahn der Konsole.",
          "Verpasst du eine Note oder schlägst ohne eine an, schaltet das Spiel die Spur deines Instruments stumm, bis du wieder eine Note triffst. Hier wählst du, wie viel davon bleibt: 0 % schaltet sie stumm wie auf der Konsole, 50 % halbiert sie, 100 % lässt sie, wie sie war. Gitarre und Bass; spielen zwei Spieler denselben Part (sie teilen sich seine Spur), ändert nur 100 % etwas. Das Schlagzeug ändert sich nicht.",
          "Die Größe des Liedtexts auf dem Bildschirm: sehr klein (50 %), klein (75 %), normal (100 %, die Größe des Spiels) oder groß (125 %). Er bleibt zentriert und im selben Abstand zum oberen Bildrand.",
          "Wie in Clone Hero: lässt du den Bund einer langen Note los, läuft sie so lange weiter, als würdest du sie noch halten. Lässt du einen Moment zu früh los, um die nächste Note zu erreichen, oder hebst du einen Finger kurz an, bricht die Note nicht ab; drückst du den Bund in dieser Zeit wieder, geht sie weiter; endet die Note in dieser Zeit, zählt sie als bis zum Ende gehalten. Solange sie verzeiht, zählt die Note weiter Punkte, als würdest du sie halten (höchstens so lange jedes Mal). Aus, wie auf der Konsole, endet eine lange Note in dem Moment, in dem du loslässt.",
          "Macht den Hintergrund in manchen Kameraeinstellungen sowie hinter den Menüs und dem Pausenmenü unscharf, wie ein Kameraobjektiv. Wie viel vom unscharfen Bild in das gemischt wird, was außerhalb des Fokus liegt. 100 % ist die Stärke der Konsole; 75, 50 und 25 % mischen weniger davon bei, sodass der Hintergrund schärfer bleibt. Der Fokus bleibt, wo die Kameraeinstellung ihn setzt. Bei 0 % ist sie aus, dann bleibt alles scharf.",
          "Verwischt die 3D-Szene entlang der Kamerabewegungen und der schnellen Bewegungen der Band, wie der Verschluss einer Kamera; nicht bei Schnitten. Die Länge der Schlieren der Bewegungsunschärfe: 100 % ist die des Spiels. Über 60 FPS bewegt sich die Bühne von einem Bild zum nächsten weniger, daher sind die Schlieren kürzer als auf der Konsole; 150 % oder 200 % bringen sie bei 120 FPS oder mehr näher heran. Sehr lange Schlieren können als einzelne Kopien des Bewegten sichtbar werden. Bei 0 % ist sie aus, dann bleibt die Szene auch in Bewegung scharf, und die Grafikkarte spart den Durchgang, der die Bewegung misst.",
          "Wie das Spiel Gitarren- und Bassnoten wertet. Standard ist das von Warriors of Rock mit einem behobenen Fehler: Auf der Konsole konnte sich das Fenster einer Note, das bei dicht folgenden Noten kleiner wird, schließen, bevor die Note die Schlaglinie erreichte; hier bleibt es um die Note. Locker (YARGs Casual) behält das ganze Fenster des Spiels auch zwischen dichten Noten und verzeiht mehr: eine längere Anschlag-Toleranz, ein Anschlag nach einem HOPO wird ignoriert, und das Infinite Front-End. Präzise (YARGs Precision) verengt das Fenster von 120 ms bis auf 40 ms zwischen dichten Noten, und Geistergriffe und Fehlanschläge zählen gegen dich. Eigene lässt dich jede Zeile unten einstellen, ausgehend vom vorherigen Profil.",
          "WoR, zentriert: die eigenen Größen des Spiels (116 ms früh, 100 ms spät, kleiner zwischen dichten Noten) um die Note gelegt. WoR (Konsole): genau wie auf der Konsole, wo sich ein verkleinertes Fenster vor der Note schließen konnte. WoR, ganz: 116 ms früh und 100 ms spät, nie kleiner. Fest: die Größe unten, nach dem frühen Anteil geteilt. Dynamisch (YARG): YARGs Fenster, die Größe unten zwischen weit entfernten Noten, bis zum kleinsten Fenster zwischen den dichtesten.",
          "Das ganze Fenster, früh und spät zusammen, in Millisekunden: YARGs 140 ms sind 70 vor der Note und 70 danach (bei 50 % frühem Anteil). Bei Fest ist es die Größe des Fensters, bei Dynamisch (YARG) seine größte. Die WoR-Fenster nutzen es nicht.",
          "Bei Dynamisch (YARG) die Größe des Fensters zwischen den dichtesten Noten; sie wächst zur Fenstergröße hin, je weiter die Noten auseinander liegen. Die anderen Fenster nutzen es nicht.",
          "Wie viel eines festen oder dynamischen (YARG) Fensters vor der Note liegt: 50 % teilt es gleich, mehr lässt dich früher spielen. Die WoR-Fenster nutzen es nicht.",
          "Schlägst du an, während eine Note im Fenster ist, wartet das Spiel so lange auf die richtigen Bünde: Ein Anschlag kurz bevor du einen Akkord fertig greifst, trifft ihn noch. Warriors of Rock nutzt 34 ms.",
          "Auf der Konsole ist ein Anschlag ohne Note im Fenster sofort ein Overstrum (0 ms). Mit einer Toleranz wartet ein so früher Anschlag so lange, bis die Note ins Fenster kommt, und trifft sie, wenn deine Bünde stimmen.",
          "Auf der Konsole verfällt ein Anschlag, der auf seine Bünde gewartet und nichts getroffen hat, einfach ohne Strafe; nur ein Anschlag ohne Note im Fenster ist ein Overstrum. Eingeschaltet beendet er, wie in YARG, deine Serie wie ein Overstrum.",
          "Triffst du einen HOPO oder Tap ohne Anschlag, ist der erste Anschlag innerhalb dieser Zeit nie ein Overstrum, wie in YARG; passen seine Bünde zur nächsten Note, trifft er sie trotzdem. Triffst du die Note früh, zählt die Zeit ab ihrem eigenen Schlag. Die Toleranz von Warriors of Rock, immer aktiv, ignoriert nur einen Anschlag derselben Bünde, für den Rest des Fensters dieser Note.",
          "Wie in YARG: Drückst du einen falschen Bund, höher als die gehaltenen, während ein HOPO oder Tap im Fenster ist (einen Geistergriff), braucht diese Note einen Anschlag: Du kannst sie nicht mehr per Hammer-on spielen. Einen Bund loszulassen ist nie ein Geistergriff. Aus, wie auf der Konsole, kosten falsche Bünde nichts.",
          "Wie in Clone Hero und YARG: Greifst du den Bund einer Hammer-on-, Pull-off- oder Tap-Note, bevor sie die Schlaglinie erreicht, zählt sie, sobald sie ins Trefferfenster kommt, ohne dass du im richtigen Moment erneut drücken musst. Der Rest bleibt wie im Spiel: ein Hammer-on braucht weiterhin die getroffene Note davor, eine Anschlagnote ihren Anschlag, und eine verpasste Note oder ein Anschlag ohne Note löscht es, nach einem Fehler greifst du neu. Nur die erste Note im Fenster wird so getroffen, wie in YARG: Bünde für eine spätere Note warten, bis die Noten davor gespielt sind. Aus, wie auf der Konsole, muss der Bund gedrückt werden, während die Note im Fenster ist.",
      },
      .choice_values = {{{}, {}, {}, {}, {"Original", "Dunkel"}, {}, {"Stumm"}, {"Sehr klein", "Klein", "Normal", "Groß"}, {"Aus"}, {"0 % (aus)"}, {"0 % (aus)"}, {"Standard (WoR)", "Locker", "Präzise", "Eigene"}, {"WoR, zentriert", "WoR (Konsole)", "WoR, ganz", "Fest", "Dynamisch (YARG)"}, {}, {}, {}, {}, {}, {"Aus", "Ein"}, {"WoR-eigene"}, {"Aus", "Ein"}, {"Aus", "Ein"}}},
      .done_title = "Die Bühne gehört dir!",
      .done_text = "Das Spiel wurde installiert. Leg gleich los oder sieh dir zuerst die Anzeige-, Grafik- und "
                   "Instrumenteinstellungen an; du kannst sie jederzeit im Launcher ändern.",
      .dlc_where = "Das Spiel zeigt die Songs in der Songliste von Schnellspiel+.",
      .extracting_title = "Die Bühne wird gestimmt",
      .extracting_text = "Das Spiel wird entpackt. Das kann ein paar Minuten dauern; schließe den Launcher nicht.",
      .keyboard_tap_title = "Anschlag beim Drücken eines Bunds",
      .keyboard_tap_hint = "Jede Bundtaste schlägt an, wenn du sie drückst; Bünde, die du innerhalb von 20 ms drückst, sind ein Akkord, ein Anschlag.",
      .part_instrument = "Gitarre",
      .part_vocals = "Gesang",
      .preset_values = {"Schrumpft mit den Abständen"},
  };
  static const GameTexts kFrench{
      .welcome_title = "Bienvenue en coulisses",
      .welcome_text = "Avant de monter sur scène, il faut installer le jeu. Le launcher extrait ses fichiers de votre ISO "
                      "Xbox 360 ; vous n'aurez à le faire qu'une fois.",
      .toggles = {
          "Bloom", "La lueur autour des lumières et des surfaces claires.",
          "Correction des couleurs", "L'ambiance de chaque salle ; désactivée, le grain l'est aussi.",
          "Grain", "Le grain sur l'image. Nécessite la correction des couleurs.",
          "Vignettage", "Des coins plus sombres, là où une salle l'active.",
          "Scène à pleine fréquence", "La salle et le groupe dessinés à chaque image, pas une sur deux.",
          "Effets d'image avant la mise à l'échelle", "Plus rapide : la lueur et le flou un peu plus doux.",
          "Temps d'image réguliers avec DLSS", "Le travail de DLSS passe à l'image suivante ; la salle s'affiche une paire d'images plus tard.",
          "Passer les vidéos d'intro", "Les logos s'arrêtent une fois chargé ; pas de film d'intro.",
          "Menu de débogage du jeu", "Le menu de débogage de Neversoft dans le menu principal et le menu pause.",
          "Effet sonore du vibrato", "La barre de vibrato fait varier la hauteur des notes tenues.",
          "Son du Star Power de World Tour", "Le Star Power avec l'écho et la réverbération de World Tour.",
          "Public", "La foule devant la scène pendant les chansons.",
          "Baisser la piste sur une erreur", "Votre partie moins forte après une erreur, comme sur la console.",
          "Notes à la vitesse de la console", "Les notes arrivent à la ligne de frappe aussi vite qu'à 100 %.",
          "Explosion à la frappe", "Flammes et étincelles sur la ligne de frappe quand vous touchez une note.",
          "Explosion du Star Power", "L'explosion bleue à chaque note touchée pendant le Star Power.",
          "Étincelles des notes tenues", "Les étincelles sur la ligne de frappe pendant une note longue.",
          "Onde des notes ouvertes et de la grosse caisse", "L'onde sur l'autoroute à une note ouverte ou à la grosse caisse.",
          "Animation du rappel des salles importées", "Leur rappel à la première chanson, comme dans leur jeu.",
          "Paroles à l'écran (karaoké)", "Les paroles de la chanson pendant que vous jouez.",
      },
      .toggle_help = {
          "Le halo autour des lumières de la scène, de la pyrotechnie et des surfaces les plus claires. Désactivé, l'image est plus nette et plus plate.",
          "La luminosité, le contraste et la saturation de chaque salle, les fondus au noir et l'image grise tant que la jauge rock est dans le rouge. Désactivée, les couleurs sont celles de la scène et le grain s'éteint avec elle : sans cette passe, il est bien plus fort.",
          "Un grain fin et animé sur l'image, comme sur pellicule. Il n'apparaît qu'avec la correction des couleurs activée.",
          "Assombrit les coins de l'image dans les salles et les moments qui l'utilisent.",
          "Le jeu dessine sa scène 3D sur deux images : la salle et le public dans l'une, le groupe et les effets d'image dans la suivante. La scène bouge donc à la moitié de la fréquence d'images (30 fois par seconde sur la console), tandis que la piste de notes et l'interface utilisent la fréquence complète. Activée, toute la scène est dessinée à chaque image : la scène aussi fluide que la piste, pour environ deux fois plus de travail par image pour le processeur et la carte graphique : à 160 FPS, même un PC rapide peut descendre vers 130 dans les chansons chargées, alors qu'à 120 FPS ou moins il garde de la marge. Si la fréquence d'images baisse, réduisez-la ou désactivez cette option.",
          "Avec DLSS, DLAA, FSR 3.1 ou une résolution plus basse sur la scène 3D seule, la lueur autour des lumières et les arrière-plans flous sont dessinés avant la mise à l'échelle, à sa résolution d'entrée, au lieu de l'être après, à celle de l'écran. Ils coûtent bien moins sur une carte graphique modeste (une RTX A2000 en 4K avec DLSS en Performance est passée de 113 à 130 images par seconde) et paraissent un peu plus doux, car la mise à l'échelle les agrandit avec le reste de l'image. Sinon, cela ne change rien.",
          "Le jeu dessine la salle sur deux images, et DLSS tombe dans la seconde : une image longue suit donc une image courte. Activé, DLSS s'exécute au début de l'image suivante : les deux images durent à peu près autant et le mouvement paraît plus régulier. La salle, le public et le groupe s'affichent une paire d'images plus tard (17 ms à 120 FPS) ; la piste de notes et l'interface ne sont pas retardées. Seulement avec la mise à l'échelle de DLSS (pas avec DLAA), et pas avec la génération d'images ni avec « Scène à pleine fréquence » activée.",
          "À chaque démarrage, le jeu montre ses logos pendant qu'il charge, puis son film d'intro. Activée, les logos s'arrêtent dès que le jeu est chargé et le film d'intro n'est pas joué : l'avis de sauvegarde automatique et le menu principal arrivent aussitôt.",
          "Ajoute l'entrée « (debug menu) » au menu principal et l'entrée Debug Menu au menu pause : le menu des développeurs du jeu (Unlock All, Skip Into Song, Change Venue, Show Song Time, Play Credits, Add 100 Quickplay Stars, ...). Ses textes sont en anglais, certaines entrées ne font rien sans les outils des développeurs, et Unlock All et Add 100 Quickplay Stars modifient votre sauvegarde comme le jeu.",
          "Activé, comme sur la console : bouger la barre de vibrato sur une note tenue fait varier la hauteur de votre instrument. Désactivé, la note garde sa hauteur ; la barre de vibrato fait toujours onduler la note sur la piste et remplit toujours le Star Power sur les notes Star Power.",
          "Dans Guitar Hero World Tour, le Star Power faisait passer votre instrument par un écho calé sur le tempo de la chanson, une réverbération et un passe-haut, réglés pour chaque instrument et pour un ou plusieurs joueurs, jusqu'à la fin du Star Power. Warriors of Rock a gardé ces réglages mais ne fait que monter la réverbération de la salle. Activé, le Star Power sonne comme dans World Tour ; le groupe, le public et le chant ne changent pas.",
          "Désactivé : la foule est masquée pendant les chansons grâce au code Soundcheck du jeu ; la salle, le groupe et les lumières restent, tout comme les acclamations du public.",
          "Activé, comme sur la console : une note ratée ou un grattement sans note baisse la piste de votre instrument jusqu'à la prochaine note réussie ; le volume dessous dit ce qu'il en reste (0 % la coupe). Désactivé, votre piste ne change jamais.",
          "Avec une perspective autre que 100 %, les notes mettent le même temps à parcourir la piste : elles arrivent donc à la ligne de frappe plus lentement sous 100 % (environ un cinquième de moins à 75 %) et plus vite au-dessus. Activé, le temps sur la piste change avec la perspective pour qu'elles y arrivent à la vitesse de la console : sous 100 % chaque note reste visible moins longtemps (en Expert 1,18 s au lieu de 1,5 à 75 % ; une piste plus longue le rend), au-dessus de 100 % plus longtemps. L'Hyperspeed du jeu s'ajoute comme d'habitude. À deux joueurs ou plus, les perspectives propres de leurs pistes rendent les notes un peu plus rapides que sur la console (4 à 7 % à 75 %). Désactivé, les temps de la console.",
          "Activé, comme sur la console, chaque note touchée explose en flammes et en étincelles sur la ligne de frappe. Désactivé, la note disparaît simplement et la ligne de frappe reste plus calme. L'explosion bleue du Star Power a son propre interrupteur.",
          "Activé, comme sur la console, pendant votre Star Power chaque note touchée explose en bleu sur la ligne de frappe. Désactivé, aucune explosion pendant le Star Power ; l'autoroute devient quand même bleue.",
          "Activé, comme sur la console, des étincelles jaillissent de la ligne de frappe tant que vous tenez une note longue, et les notes ouvertes tenues de la basse brillent sur l'autoroute. Désactivé, rien de cela ; la note, ses points et le vibrato ne changent pas.",
          "Activé, comme sur la console, une note ouverte (ou la grosse caisse à la batterie) envoie une onde de lumière sur la ligne de frappe. Désactivé, l'onde n'est pas dessinée.",
          "Les salles importées de GH5 et de Band Hero jouent l'animation de leur scène de rappel, avec son son, à la première chanson, comme dans la carrière de leur jeu : la scène se transforme devant vous avant le début de la chanson. Désactivé, la scène est déjà telle qu'après le rappel dès la première chanson et la chanson commence par l'intro courte habituelle ; le son du rappel n'est pas joué.",
          "Les paroles de la chanson à l'écran pendant que vous jouez de la guitare, de la basse ou de la batterie, comme dans Clone Hero : la ligne en cours et la suivante, sans micro ni score. C'est l'affichage de paroles du jeu lui-même, jamais activé dans la version publiée. Pas affichées avec un chanteur dans le groupe, à quatre joueurs, ni pour vos propres chansons (Clone Hero, Rock Band).",
      },
      .choices = {
          "Taille de la piste", "La taille de la piste de notes.",
          "Largeur de la piste", "Plus étroite ou plus large, à la même hauteur.",
          "Longueur de la piste", "Les notes vues plus tôt, venant de plus loin.",
          "Perspective de la piste", "L'inclinaison de la piste : plus plate ou plus raide.",
          "Style de la piste", "L'aspect de la piste derrière les notes.",
          "Opacité de la piste", "Ce qu'on voit de la salle à travers la piste.",
          "Volume de l'instrument sur une erreur", "Le volume de votre partie quand vous ratez une note.",
          "Taille des paroles", "La taille des paroles à l'écran.",
          "Tolérance au relâchement des notes tenues", "Combien de temps une note tenue pardonne qu'on lâche sa frette.",
          "Intensité de la profondeur de champ", "À quel point l'arrière-plan est flou ; 0 % la désactive.",
          "Intensité du flou de mouvement", "La longueur de ses traînées ; 0 % le désactive.",
          "Préréglage", "Par défaut : celui de Warriors of Rock ; Décontracté et Précis sont ceux de YARG.",
          "Fenêtre de frappe", "Où se trouve la fenêtre d'une note, et sa taille.",
          "Taille de la fenêtre", "Avant et après ensemble : celle de la fixe, ou la plus grande de YARG.",
          "Plus petite fenêtre", "La fenêtre de YARG entre les notes les plus rapprochées.",
          "Part avant la note", "Quelle part de la fenêtre se trouve avant la note.",
          "Tolérance de grattage", "Combien de temps un grattage attend ses frettes.",
          "Tolérance de grattage sans note", "Combien de temps un grattage attend qu'une note entre dans la fenêtre.",
          "Grattage raté = overstrum", "Un grattage qui ne touche rien casse ta série.",
          "Tolérance de HOPO", "Combien de temps après un HOPO ou un tap un grattage est pardonné.",
          "Anti-ghosting", "Une mauvaise frette avant un HOPO l'oblige à être grattée.",
          "Front-end infini", "Les HOPO et les taps frettés en avance comptent dès qu'ils entrent dans la fenêtre.",
      },
      .choice_help = {
          "Réduit ou agrandit la piste de notes, le tout dans les mêmes proportions, vers le bas de l'écran : les notes, les bords, le rock-mètre et la jauge de Star Power avec elle. Plus elle est petite, plus on voit la scène autour et plus les notes paraissent lentes : elles mettent le même temps sur une piste plus courte. Elle s'applique à tous les joueurs ; à deux ou plus, la réduction du jeu s'y ajoute. 100 % est la taille de la console.",
          "Rend la piste plus étroite ou plus large sans la raccourcir. Les notes, les boutons, les notes longues, les cordes et les effets de la ligne de frappe rétrécissent ou grandissent avec elle de façon uniforme, sans se déformer, et les bords se rapprochent ou s'éloignent avec elle. Le rock-mètre et la jauge de Star Power gardent leur taille. S'applique à tous les joueurs, en plus de la taille. 100 % est la largeur de la console.",
          "Montre chaque note d'autant plus tôt, comme dans Clone Hero : la piste de la console se prolonge au-delà de son bout lointain dans sa propre perspective, elle devient donc un peu plus haute et les notes en plus viennent de plus loin, tandis que chaque note arrive à la ligne de frappe à la même vitesse. En Expert, une note apparaît normalement 1,5 s avant que vous la jouiez ; à 150 %, 2,25 s. Le timing pour toucher les notes ne change pas. S'applique à tous les joueurs. Avec une perspective plus plate, la partie en plus prend davantage d'écran. 100 % est la piste de la console.",
          "La perspective de la piste, comme si la caméra regardait de plus haut (sous 100 % : le bout lointain plus large et ses notes plus grandes, plus de piste facile à lire) ou de plus bas (au-dessus de 100 % : le bout lointain plus étroit et plus tassé). Les notes mettent le même temps à parcourir la piste : sous 100 % elles avancent donc plus lentement près de la ligne de frappe (environ un cinquième de moins à 75 %), et plus vite au-dessus de 100 % ; l'interrupteur dessous garde la vitesse de la console, ou l'Hyperspeed du jeu le compense. La longueur ci-dessus prolonge la même perspective. 100 % est celle de la console.",
          "Sombre est la piste noire de la communauté : l'image de la piste devient noire, pour que les notes, les notes tenues et les lignes ressortent.",
          "Sous 100 %, la salle se voit à travers la piste de notes : les notes, les lignes et les bords restent opaques. 100 % est la piste opaque de la console.",
          "Quand vous ratez une note ou grattez sans note, le jeu coupe la piste de votre instrument jusqu'à la prochaine note réussie. Ici vous choisissez ce qu'il en reste : 0 % la coupe comme sur la console, 50 % la réduit de moitié, 100 % la laisse telle quelle. Guitare et basse ; avec deux joueurs sur la même partie (ils partagent sa piste), seul 100 % la change. La batterie ne change pas.",
          "La taille des paroles à l'écran : très petite (50 %), petite (75 %), normale (100 %, celle du jeu) ou grande (125 %). Elles restent centrées et à la même distance du haut de l'écran.",
          "Comme dans Clone Hero : quand vous lâchez la frette d'une note tenue, la note continue aussi longtemps que si vous la teniez encore. Lâchez un instant trop tôt pour atteindre la note suivante, ou levez un doigt un instant, et la note n'est pas perdue ; appuyez de nouveau sur la frette dans ce délai et elle continue ; si la note se termine dans ce délai, elle compte comme tenue jusqu'au bout. Pendant la tolérance, la note continue de marquer des points comme si elle était tenue (au plus cette durée à chaque fois). Désactivé, comme sur la console, une note tenue s'arrête dès que vous lâchez.",
          "Floute l'arrière-plan dans certains plans de caméra et derrière les menus et le menu pause, comme un objectif. La part de l'image floue mélangée à ce qui est hors de la mise au point. 100 % est l'intensité de la console ; 75, 50 et 25 % en mélangent moins, et l'arrière-plan reste plus net. La mise au point reste là où chaque plan la place. À 0 %, elle est désactivée : tout reste net.",
          "Floute la scène 3D le long des mouvements de la caméra et des gestes rapides du groupe, comme l'obturateur d'une caméra ; pas aux changements de plan. La longueur des traînées du flou de mouvement : 100 % est celle du jeu. Au-delà de 60 FPS la scène bouge moins d'une image à la suivante, donc les traînées sont plus courtes que sur la console ; 150 % ou 200 % les en rapprochent à 120 FPS ou plus. Des traînées très longues peuvent apparaître comme des copies séparées de ce qui bouge. À 0 %, il est désactivé : la scène reste nette en mouvement et la carte graphique saute la passe qui mesure le mouvement.",
          "Comment le jeu juge les notes de guitare et de basse. Par défaut, c'est celui de Warriors of Rock avec un défaut corrigé : sur la console, la fenêtre d'une note, réduite quand les notes sont rapprochées, pouvait se fermer avant que la note atteigne la ligne de frappe ; ici, elle reste autour de la note. Décontracté (le Casual de YARG) garde toute la fenêtre du jeu même entre des notes rapprochées et pardonne davantage : une tolérance de grattage plus longue, un grattage après un HOPO ignoré, et le front-end infini. Précis (le Precision de YARG) réduit la fenêtre de 120 ms jusqu'à 40 ms entre des notes rapprochées, et compte contre toi les frettes fantômes et les grattages ratés. Personnalisé te laisse régler chaque ligne ci-dessous, à partir du préréglage que tu avais.",
          "WoR, centrée : les tailles du jeu (116 ms avant, 100 ms après, plus petites entre des notes rapprochées) placées autour de la note. WoR (console) : exactement comme sur la console, où une fenêtre réduite pouvait se fermer avant la note. WoR, entière : 116 ms avant et 100 ms après, jamais réduite. Fixe : la taille ci-dessous, répartie selon la part avant la note. Dynamique (YARG) : la fenêtre de YARG, la taille ci-dessous entre des notes éloignées, jusqu'à la plus petite fenêtre entre les plus rapprochées.",
          "Toute la fenêtre, avant et après ensemble, en millisecondes : les 140 ms de YARG font 70 avant la note et 70 après (avec une part avant de 50 %). Avec Fixe, c'est la taille de la fenêtre ; avec Dynamique (YARG), sa plus grande. Les fenêtres WoR ne l'utilisent pas.",
          "Avec Dynamique (YARG), la taille de la fenêtre entre les notes les plus rapprochées ; elle grandit vers la taille de la fenêtre à mesure que les notes s'éloignent. Les autres fenêtres ne l'utilisent pas.",
          "Quelle part d'une fenêtre Fixe ou Dynamique (YARG) se trouve avant la note : 50 % la partage également, plus te permet de jouer plus tôt. Les fenêtres WoR ne l'utilisent pas.",
          "Quand tu grattes avec une note dans la fenêtre, le jeu attend aussi longtemps les bonnes frettes : un grattage un instant avant de finir un accord le touche quand même. Celle de Warriors of Rock est de 34 ms.",
          "Sur la console, un grattage sans note dans la fenêtre est aussitôt un overstrum (0 ms). Avec une tolérance, un grattage aussi tôt attend aussi longtemps que la note entre dans la fenêtre, et la touche si tes frettes sont bonnes.",
          "Sur la console, un grattage qui a attendu ses frettes sans rien toucher expire simplement, sans pénalité ; seul un grattage sans note dans la fenêtre est un overstrum. Activé, comme dans YARG, il casse ta série comme un overstrum.",
          "Quand tu touches un HOPO ou un tap sans gratter, le premier grattage dans ce délai n'est jamais un overstrum, comme dans YARG ; si ses frettes correspondent à la note suivante, il la touche quand même. Si tu touches la note en avance, le délai compte depuis son propre temps. Celle de Warriors of Rock, toujours active, ignore seulement un grattage des mêmes frettes, pendant le reste de la fenêtre de cette note.",
          "Comme dans YARG : appuyer sur une mauvaise frette, plus haute que celles que tu tenais, pendant qu'un HOPO ou un tap est dans la fenêtre (une frette fantôme), oblige à gratter cette note : tu ne peux plus la jouer en hammer-on. Relâcher une frette n'est jamais une frette fantôme. Désactivé, comme sur la console, les mauvaises frettes ne coûtent rien.",
          "Comme dans Clone Hero et YARG : appuyez sur la frette d'une note hammer-on, pull-off ou tap avant qu'elle n'atteigne la ligne de frappe, et elle compte dès qu'elle entre dans la fenêtre de frappe, sans réappuyer au bon moment. Le reste est celui du jeu : un hammer-on demande toujours la note précédente touchée, une note grattée son grattement, et une note ratée ou un grattement sans note l'efface, donc après une erreur vous frettez de nouveau. Seule la première note de la fenêtre est touchée ainsi, comme dans YARG : les frettes tenues pour une note suivante attendent que les notes d'avant soient jouées. Désactivé, comme sur la console, la frette doit être pressée pendant que la note est dans la fenêtre.",
      },
      .choice_values = {{{}, {}, {}, {}, {"Originale", "Sombre"}, {}, {"Coupé"}, {"Très petite", "Petite", "Normale", "Grande"}, {"Désactivée"}, {"0 % (désactivée)"}, {"0 % (désactivé)"}, {"Par défaut (WoR)", "Décontracté", "Précis", "Personnalisé"}, {"WoR, centrée", "WoR (console)", "WoR, entière", "Fixe", "Dynamique (YARG)"}, {}, {}, {}, {}, {}, {"Désactivé", "Activé"}, {"Celle de WoR"}, {"Désactivé", "Activé"}, {"Désactivé", "Activé"}}},
      .done_title = "La scène est à vous !",
      .done_text = "Le jeu a été installé. Allez jouer tout de suite, ou vérifiez d'abord les réglages d'affichage, "
                   "graphiques et de vos instruments ; vous pourrez toujours les changer dans le launcher.",
      .dlc_where = "Le jeu affiche les chansons dans la liste de Partie rapide+.",
      .extracting_title = "On accorde la scène",
      .extracting_text = "Le jeu est en cours d'extraction. Cela peut prendre quelques minutes ; ne fermez pas le "
                         "launcher.",
      .keyboard_tap_title = "Gratter en appuyant sur une frette",
      .keyboard_tap_hint = "Chaque touche de frette gratte quand vous l'appuyez ; les frettes appuyées à moins de 20 ms d'intervalle forment un accord, un seul grattage.",
      .part_instrument = "Guitare",
      .part_vocals = "Chant",
      .preset_values = {"Réduite selon l'écart"},
  };
  static const GameTexts kSpanish{
      .welcome_title = "Bienvenido al backstage",
      .welcome_text = "Antes de subir al escenario hay que instalar el juego. El launcher extrae los archivos desde tu "
                      "ISO de Xbox 360; solo tendrás que hacerlo una vez.",
      .toggles = {
          "Bloom", "El resplandor alrededor de las luces y superficies claras.",
          "Corrección de color", "El aspecto de cada escenario; al desactivarla se apaga el grano.",
          "Grano de película", "El grano sobre la imagen. Necesita la corrección de color.",
          "Viñeta", "Esquinas más oscuras, donde un escenario la activa.",
          "Escenario a cuadros completos", "El escenario y la banda en cada cuadro, no en uno de cada dos.",
          "Efectos de pantalla antes del escalado", "Más rápido: el brillo y el desenfoque un poco más suaves.",
          "Tiempos de cuadro parejos con DLSS", "El trabajo de DLSS pasa al cuadro siguiente; el escenario se muestra un par de cuadros después.",
          "Saltar los videos de introducción", "Los logos terminan al cargar; sin película de intro.",
          "Menú de depuración del juego", "El menú de depuración de Neversoft en el menú principal y en el de pausa.",
          "Efecto de sonido del whammy", "La palanca de whammy dobla el tono de tus notas largas.",
          "Sonido del Star Power de World Tour", "El Star Power con el eco y la reverberación de World Tour.",
          "Público", "La multitud frente al escenario durante las canciones.",
          "Bajar la pista al fallar", "Tu parte más baja después de fallar, como en la consola.",
          "Notas a la velocidad de la consola", "Las notas llegan a la línea de golpe tan rápido como al 100 %.",
          "Estallido al acertar", "Flamas y chispas en la línea de golpe al acertar una nota.",
          "Estallido de Star Power", "El estallido azul al acertar mientras tu Star Power está activo.",
          "Chispas de las notas largas", "Las chispas en la línea de golpe mientras mantienes una nota larga.",
          "Onda de la nota abierta y del bombo", "La onda sobre el highway al tocar una nota abierta o el bombo.",
          "Animación del encore de las salas importadas", "Su encore en la primera canción, como en su juego.",
          "Letra en pantalla (karaoke)", "La letra de la canción mientras tocas un instrumento.",
      },
      .toggle_help = {
          "El halo de luz alrededor de las luces del escenario, la pirotecnia y las superficies más brillantes. Desactivado, la imagen se ve más nítida y plana.",
          "El brillo, el contraste y la saturación de cada escenario, los fundidos a negro y la imagen gris mientras el medidor de rock está en rojo. Desactivada, se ven los colores propios de la escena y el grano de película se apaga con ella: sin esta pasada el grano es mucho más fuerte.",
          "Un grano fino y en movimiento sobre la imagen, como en una película. Solo se ve con la corrección de color activada.",
          "Oscurece las esquinas de la imagen en los escenarios y momentos que la usan.",
          "El juego dibuja su escena 3D en dos cuadros: el escenario y el público en uno, la banda y los efectos de imagen en el siguiente. Así el escenario se mueve a la mitad de los cuadros por segundo (30 veces por segundo en la consola), mientras el highway de notas y el HUD van a la tasa completa. Activado, toda la escena se dibuja en cada cuadro: el escenario tan fluido como el highway, a cambio de cerca del doble de trabajo por cuadro para el procesador y la tarjeta gráfica: a 160 FPS incluso un PC rápido puede bajar a unos 130 en canciones cargadas, mientras que a 120 FPS o menos le queda margen. Si bajan los cuadros por segundo, bájalos o desactívalo.",
          "Con DLSS, DLAA, FSR 3.1 o una resolución más baja solo en la escena 3D, el resplandor alrededor de las luces y los fondos desenfocados se dibujan antes del escalado, a su resolución de entrada, en vez de después a la de la pantalla. Cuestan mucho menos en una tarjeta gráfica modesta (una RTX A2000 en 4K con DLSS en Rendimiento pasó de 113 a 130 cuadros por segundo) y se ven un poco más suaves, porque el escalado los agranda junto con el resto de la imagen. Si no, no cambia nada.",
          "El juego dibuja el escenario en dos cuadros y DLSS cae en el segundo, así que a un cuadro corto le sigue uno largo. Activado, DLSS se ejecuta al inicio del cuadro siguiente: los dos cuadros tardan más o menos lo mismo y el movimiento se ve más parejo. El escenario, el público y la banda se muestran un par de cuadros después (17 ms a 120 FPS); el highway de notas y el HUD no se retrasan. Solo con el escalado de DLSS (no con DLAA), y no con generación de cuadros ni con «Escenario a cuadros completos» activado.",
          "En cada inicio el juego muestra sus logos mientras carga y después su película de introducción. Activado, los logos terminan en cuanto el juego cargó y la película de introducción no se reproduce: el aviso de guardado automático y el menú principal llegan enseguida.",
          "Añade la opción «(debug menu)» al menú principal y Debug Menu al de pausa: el menú que usaban los desarrolladores del juego (Unlock All, Skip Into Song, Change Venue, Show Song Time, Play Credits, Add 100 Quickplay Stars, ...). Sus textos están en inglés, algunas opciones no hacen nada sin las herramientas de los desarrolladores, y Unlock All y Add 100 Quickplay Stars cambian tu partida guardada como jugar.",
          "Activado, como en la consola, mover la palanca de whammy en una nota larga dobla el tono de tu instrumento. Desactivado, la nota mantiene su tono; la palanca sigue haciendo ondular la nota en el highway y sigue llenando el Star Power en las notas de Star Power.",
          "En Guitar Hero World Tour, el Star Power pasaba tu instrumento por un eco al tempo de la canción, una reverberación y un filtro pasa altos, ajustados para cada instrumento y para uno o varios jugadores, hasta que terminaba el Star Power. Warriors of Rock conservó esos ajustes pero solo sube la reverberación del escenario. Activado, el Star Power suena como en World Tour; la banda, el público y la voz no cambian.",
          "Desactivado, el público se oculta durante las canciones con el truco Soundcheck del propio juego: el escenario, la banda y las luces se quedan, y también los gritos del público.",
          "Activado, como en la consola, una nota fallada o un rasgueo sin nota bajan la pista de tu instrumento hasta que aciertes otra; el volumen de abajo dice cuánto queda (0 % la silencia). Desactivado, tu pista nunca cambia.",
          "Con una perspectiva distinta de 100 % las notas tardan lo mismo en recorrer el highway, así que llegan a la línea de golpe más lento bajo 100 % (cerca de una quinta parte menos al 75 %) y más rápido sobre 100 %. Activado, el tiempo en el highway cambia con la perspectiva para que lleguen a la velocidad de la consola: bajo 100 % cada nota se ve menos tiempo (en Experto 1,18 s en vez de 1,5 al 75 %; un highway más largo lo devuelve), sobre 100 % más tiempo. El Hyperspeed del juego funciona encima como siempre. Con dos o más jugadores, las perspectivas propias de sus highways hacen las notas algo más rápidas que en la consola (4-7 % al 75 %). Desactivado, los tiempos de la consola.",
          "Activado, como en la consola, cada nota que aciertas estalla en flamas y chispas sobre la línea de golpe. Desactivado, la nota simplemente desaparece y la línea de golpe queda más tranquila. El estallido azul del Star Power tiene su propio interruptor.",
          "Activado, como en la consola, mientras tu Star Power está activo cada acierto estalla en azul sobre la línea de golpe. Desactivado, los aciertos no muestran estallido durante el Star Power; el highway se sigue poniendo azul.",
          "Activado, como en la consola, saltan chispas de la línea de golpe mientras mantienes una nota larga, y las notas abiertas largas del bajo brillan sobre el highway. Desactivado, no se ve ninguna de las dos; la nota, sus puntos y el whammy no cambian.",
          "Activado, como en la consola, una nota abierta (o el bombo en la batería) lanza una onda de luz sobre la línea de golpe. Desactivado, la onda no se dibuja.",
          "Las salas importadas de GH5 y Band Hero reproducen la animación de su escenario de encore, con su sonido, en la primera canción, como en la carrera de su juego: el escenario cambia frente a ti antes de que empiece la canción. Desactivada, el escenario ya está como después del encore desde la primera canción y la canción empieza con la intro corta de siempre; el sonido del encore no se reproduce.",
          "La letra de la canción en pantalla mientras tocas guitarra, bajo o batería, como en Clone Hero: la frase actual y la siguiente, sin micrófono ni puntuación. Es la pantalla de letras del propio juego, que su versión publicada nunca encendió. No se muestra con un cantante en la banda, con cuatro jugadores ni en tus propias canciones (Clone Hero, Rock Band).",
      },
      .choices = {
          "Escala del highway", "El tamaño del highway de notas.",
          "Ancho del highway", "Más angosto o más ancho, a la misma altura.",
          "Largo del highway", "Las notas se ven antes, desde más lejos.",
          "Perspectiva del highway", "Qué tan inclinado se ve el highway: más plano o más empinado.",
          "Estilo del highway", "El aspecto del highway detrás de las notas.",
          "Opacidad del highway", "Cuánto del escenario se ve a través del highway.",
          "Volumen del instrumento al fallar", "Qué tan fuerte queda tu parte cuando fallas una nota.",
          "Tamaño de la letra", "Qué tan grande se ve la letra en pantalla.",
          "Tolerancia al soltar notas largas", "Cuánto perdona una nota larga que sueltes su traste.",
          "Intensidad de la profundidad de campo", "Qué tanto se desenfoca el fondo; 0 % la desactiva.",
          "Intensidad del desenfoque de movimiento", "Qué tan largas son sus estelas; 0 % lo desactiva.",
          "Preset", "El predeterminado es el de Warriors of Rock; Casual y Preciso son los de YARG.",
          "Ventana de golpeo", "Dónde está la ventana de una nota y qué tan grande es.",
          "Tamaño de la ventana", "Antes y después juntos: el de la fija, o el mayor de YARG.",
          "Ventana mínima", "La ventana de YARG entre las notas más juntas.",
          "Parte antes de la nota", "Cuánto de la ventana va antes de la nota.",
          "Tolerancia de rasgueo", "Cuánto espera un rasgueo a sus trastes.",
          "Tolerancia de rasgueo sin nota", "Cuánto espera un rasgueo a que una nota entre en la ventana.",
          "Rasgueo fallado = overstrum", "Un rasgueo que no acierta nada rompe tu racha.",
          "Tolerancia de HOPO", "Cuánto tiempo tras un HOPO o tap se perdona un rasgueo.",
          "Anti-ghosting", "Un traste equivocado antes de un HOPO hace que necesite rasgueo.",
          "Infinite front-end", "Los HOPO y taps presionados antes cuentan al entrar en la ventana.",
      },
      .choice_help = {
          "Hace el highway de notas más pequeño o más grande, todo en la misma proporción, hacia el borde inferior de la pantalla: las notas, los bordes, el medidor de rock y el de Star Power con él. Cuanto más pequeño, más se ve del escenario alrededor y más lentas parecen las notas: tardan lo mismo en un highway más corto. Aplica a todos los jugadores; con dos o más se suma la reducción propia del juego. 100 % es el tamaño de la consola.",
          "Hace el highway más angosto o más ancho sin acortarlo. Las notas, los botones, las notas largas, las cuerdas y los efectos de la línea de golpe se encogen o crecen parejo con él, sin deformarse, y los rieles se acercan o se alejan con sus bordes. El medidor de rock y el de Star Power conservan su tamaño. Aplica a todos los jugadores, encima de la escala. 100 % es el ancho de la consola.",
          "Muestra cada nota así de antes, como en Clone Hero: el highway de la consola continúa más allá de su extremo lejano en su propia perspectiva, así que se hace un poco más alto y las notas de más vienen desde más lejos, mientras cada nota llega a la línea de golpe a la misma velocidad. En Experto una nota aparece normalmente 1,5 s antes de tocarla; al 150 %, 2,25 s. El momento para acertar las notas no cambia. Vale para todos los jugadores. Con una perspectiva más plana, la parte de más ocupa más pantalla. 100 % es el highway de la consola.",
          "La perspectiva del highway, como si la cámara mirara desde más arriba (bajo 100 %: el extremo lejano más ancho y sus notas más grandes, se lee más del highway) o desde más abajo (sobre 100 %: el extremo lejano más angosto y más comprimido). Las notas tardan lo mismo en recorrer el highway, así que bajo 100 % se mueven más lento cerca de la línea de golpe (cerca de una quinta parte menos al 75 %) y sobre 100 % más rápido: el interruptor de abajo mantiene la velocidad de la consola, o el Hyperspeed del juego lo compensa. El largo de arriba continúa la misma perspectiva. 100 % es la de la consola.",
          "Oscuro es el highway negro de la comunidad: la imagen del highway se vuelve negra, así las notas, las notas largas y las líneas resaltan.",
          "Bajo 100 % el escenario se ve a través del highway de notas: las notas, las líneas y los bordes siguen opacos. 100 % es el highway opaco de la consola.",
          "Cuando fallas una nota o rasgueas sin nota, el juego silencia la pista de tu instrumento hasta que aciertes otra. Aquí eliges cuánto queda: 0 % la silencia como en la consola, 50 % la deja a la mitad, 100 % la deja como estaba. Guitarra y bajo; con dos jugadores en la misma parte (comparten su pista) solo 100 % la cambia. La batería no cambia.",
          "El tamaño de la letra en pantalla: muy pequeña (50 %), pequeña (75 %), normal (100 %, el tamaño del juego) o grande (125 %). Sigue centrada y a la misma distancia del borde superior.",
          "Como en Clone Hero: cuando sueltas el traste de una nota larga, la nota sigue este tiempo como si la mantuvieras. Si la sueltas un momento antes para llegar a la siguiente nota, o levantas un dedo un instante, la nota larga no se corta; si vuelves a presionar el traste dentro de ese tiempo, sigue; si la nota termina dentro de ese tiempo, cuenta como mantenida hasta el final. Mientras perdona, la nota sigue sumando puntos como si la mantuvieras (como mucho este tiempo cada vez). Desactivada, como en la consola, una nota larga termina en el momento en que la sueltas.",
          "Desenfoca el fondo en algunas tomas de cámara y detrás de los menús y la pausa, como el lente de una cámara. Cuánto de la copia desenfocada se mezcla en lo que está fuera de foco. 100 % es la intensidad de la consola; 75, 50 y 25 % mezclan menos y el fondo se ve más nítido. El foco se queda donde cada toma de cámara lo pone. Al 0 % se desactiva: todo se ve nítido.",
          "Difumina la escena 3D a lo largo de los movimientos de la cámara y de los movimientos rápidos de la banda, como el obturador de una cámara; no en los cortes de cámara. El largo de las estelas del desenfoque de movimiento: 100 % es el del juego. Por encima de 60 FPS el escenario se mueve menos de un cuadro al siguiente, así que las estelas son más cortas que en la consola; 150 % o 200 % las acercan a 120 FPS o más. Estelas muy largas pueden verse como copias separadas de lo que se mueve. Al 0 % se desactiva: la escena se ve nítida en movimiento y la tarjeta gráfica se salta la pasada que mide el movimiento.",
          "Cómo juzga el juego las notas de guitarra y bajo. Predeterminado es el de Warriors of Rock con un fallo corregido: en la consola, la ventana de una nota, que se achica cuando las notas están juntas, podía cerrarse antes de que la nota llegara a la línea; aquí se queda alrededor de la nota. Casual (el Casual de YARG) mantiene la ventana completa del juego también entre notas juntas y perdona más: más tolerancia de rasgueo, un rasgueo tras un HOPO ignorado, y el infinite front-end. Preciso (el Precision de YARG) estrecha la ventana de 120 ms hasta 40 ms entre notas juntas, y cuenta en tu contra los trastes fantasma y los rasgueos fallados. Personalizado te deja ajustar cada fila de abajo, empezando por el preset que tenías.",
          "WoR, centrada: los tamaños propios del juego (116 ms antes, 100 ms después, más pequeños entre notas juntas) colocados alrededor de la nota. WoR (consola): exactamente como en la consola, donde una ventana achicada podía cerrarse antes de la nota. WoR, completa: 116 ms antes y 100 ms después, nunca más pequeña. Fija: el tamaño de abajo, repartido según la parte antes de la nota. Dinámica (YARG): la ventana de YARG, el tamaño de abajo entre notas separadas, hasta la ventana mínima entre las más juntas.",
          "La ventana completa, antes y después juntos, en milisegundos: los 140 ms de YARG son 70 antes de la nota y 70 después (con una parte antes del 50 %). Con Fija es el tamaño de la ventana; con Dinámica (YARG), el mayor. Las ventanas de WoR no lo usan.",
          "Con Dinámica (YARG), el tamaño de la ventana entre las notas más juntas; crece hacia el tamaño de la ventana a medida que las notas se separan. Las otras ventanas no lo usan.",
          "Cuánto de una ventana Fija o Dinámica (YARG) va antes de la nota: 50 % la reparte por igual, más te deja tocar antes. Las ventanas de WoR no lo usan.",
          "Cuando rasgueas con una nota en la ventana, el juego espera este tiempo a los trastes correctos: un rasgueo un instante antes de terminar de formar un acorde todavía lo acierta. El de Warriors of Rock es de 34 ms.",
          "En la consola, un rasgueo sin nota en la ventana es un overstrum en el acto (0 ms). Con una tolerancia, un rasgueo así de adelantado espera este tiempo a que la nota entre en la ventana, y la acierta si tus trastes son los correctos.",
          "En la consola, un rasgueo que esperó a sus trastes y no acertó nada simplemente caduca, sin castigo; solo un rasgueo sin nota en la ventana es un overstrum. Activado, como en YARG, rompe tu racha como un overstrum.",
          "Cuando aciertas un HOPO o un tap sin rasguear, el primer rasgueo dentro de este tiempo nunca es overstrum, como en YARG; si sus trastes coinciden con la siguiente nota, la acierta igual. Si aciertas la nota antes de tiempo, el tiempo cuenta desde su propio pulso. La de Warriors of Rock, siempre activa, solo ignora un rasgueo de los mismos trastes, durante lo que queda de la ventana de esa nota.",
          "Como en YARG: pisar un traste equivocado, más alto que los que tenías, mientras un HOPO o un tap está en la ventana (un traste fantasma), hace que esa nota necesite rasgueo: ya no puedes tocarla con hammer-on. Soltar un traste nunca es un traste fantasma. Desactivado, como en la consola, los trastes equivocados no cuestan nada.",
          "Como en Clone Hero y YARG: si mantienes el traste de una nota hammer-on, pull-off o tap antes de que llegue a la línea de golpe, cuenta en cuanto entra en la ventana de acierto, sin volver a presionarlo en el momento justo. Lo demás es del juego: un hammer-on sigue necesitando la nota anterior acertada, una nota rasgueada su rasgueo, y una nota fallada o un rasgueo sin nota lo borra, así que después de fallar vuelves a presionar. Solo la primera nota de la ventana se acierta así, como en YARG: los trastes de una nota posterior esperan a que se toquen las de antes. Desactivado, como en la consola, el traste se presiona mientras la nota está dentro de la ventana.",
      },
      .choice_values = {{{}, {}, {}, {}, {"Original", "Oscuro"}, {}, {"Silenciado"}, {"Muy pequeña", "Pequeña", "Normal", "Grande"}, {"Desactivada"}, {"0 % (desactivada)"}, {"0 % (desactivado)"}, {"Predeterminado (WoR)", "Casual", "Preciso", "Personalizado"}, {"WoR, centrada", "WoR (consola)", "WoR, completa", "Fija", "Dinámica (YARG)"}, {}, {}, {}, {}, {}, {"Desactivado", "Activado"}, {"La de WoR"}, {"Desactivado", "Activado"}, {"Desactivado", "Activado"}}},
      .done_title = "¡El escenario es tuyo!",
      .done_text = "El juego se instaló correctamente. Puedes salir a tocar ya o revisar primero los ajustes de pantalla, "
                   "gráficos y tus instrumentos; siempre podrás cambiarlos desde el launcher.",
      .dlc_where = "El juego muestra las canciones en la lista de canciones de Partida rápida+.",
      .extracting_title = "Afinando el escenario",
      .extracting_text = "Estamos extrayendo el juego. Puede tardar unos minutos; no cierres el launcher.",
      .keyboard_tap_title = "Activar rasgueo al presionar botón",
      .keyboard_tap_hint = "Cada tecla de traste rasguea al presionarla; los trastes que presiones con menos de 20 ms de diferencia cuentan como un acorde: un solo rasgueo.",
      .part_instrument = "Guitarra",
      .part_vocals = "Voz",
      .preset_values = {"Se achica según la separación"},
  };
  static const GameTexts kItalian{
      .welcome_title = "Benvenuto nel backstage",
      .welcome_text = "Prima di salire sul palco bisogna installare il gioco. Il launcher estrae i file dalla tua ISO "
                      "Xbox 360; dovrai farlo una sola volta.",
      .toggles = {
          "Bloom", "Il bagliore attorno alle luci e alle superfici chiare.",
          "Correzione del colore", "L'aspetto di ogni locale; disattivata spegne anche la grana.",
          "Grana", "La grana sull'immagine. Richiede la correzione del colore.",
          "Vignettatura", "Angoli più scuri, dove un locale la attiva.",
          "Palco a frequenza piena", "Il locale e la band disegnati in ogni fotogramma, non uno sì e uno no.",
          "Effetti dello schermo prima dell'upscaling", "Più veloce: il bagliore e la sfocatura un po' più morbidi.",
          "Tempi dei fotogrammi regolari con DLSS", "Il lavoro di DLSS passa al fotogramma successivo; il locale appare una coppia di fotogrammi dopo.",
          "Salta i video introduttivi", "I loghi finiscono a caricamento finito; niente filmato.",
          "Menu di debug del gioco", "Il menu di debug di Neversoft nel menu principale e nel menu di pausa.",
          "Effetto sonoro della leva whammy", "La leva whammy piega l'intonazione delle note lunghe.",
          "Suono dello Star Power di World Tour", "Lo Star Power con l'eco e il riverbero di World Tour.",
          "Pubblico", "La folla davanti al palco durante le canzoni.",
          "Abbassa la traccia sugli errori", "La tua parte più bassa dopo un errore, come sulla console.",
          "Note alla velocità della console", "Le note arrivano alla linea di battuta veloci come al 100 %.",
          "Esplosione al colpo", "Fiamme e scintille sulla linea di battuta quando colpisci una nota.",
          "Esplosione dello Star Power", "L'esplosione blu a ogni colpo mentre lo Star Power è attivo.",
          "Scintille delle note lunghe", "Le scintille sulla linea di battuta mentre tieni una nota lunga.",
          "Onda delle note aperte e della cassa", "L'onda sull'autostrada a una nota aperta o alla cassa.",
          "Animazione del bis dei locali importati", "Il loro bis alla prima canzone, come nel loro gioco.",
          "Testo a schermo (karaoke)", "Il testo del brano mentre suoni uno strumento.",
      },
      .toggle_help = {
          "L'alone di luce attorno alle luci del palco, alla pirotecnica e alle superfici più luminose. Disattivato, l'immagine è più nitida e piatta.",
          "La luminosità, il contrasto e la saturazione di ogni locale, le dissolvenze al nero e l'immagine grigia mentre l'indicatore rock è nel rosso. Disattivata, si vedono i colori propri della scena e la grana si spegne con essa: senza questo passaggio è molto più forte.",
          "Una grana fine e in movimento sull'immagine, come su pellicola. Si vede solo con la correzione del colore attiva.",
          "Scurisce gli angoli dell'immagine nei locali e nei momenti che la usano.",
          "Il gioco disegna la sua scena 3D su due fotogrammi: il locale e il pubblico in uno, la band e gli effetti d'immagine nel successivo. Così il palco si muove alla metà della frequenza dei fotogrammi (30 volte al secondo sulla console), mentre la pista delle note e l'HUD usano la frequenza piena. Attivato, tutta la scena viene disegnata in ogni fotogramma: il palco fluido come la pista, per circa il doppio del lavoro per fotogramma per il processore e la scheda grafica: a 160 FPS anche un PC veloce può scendere a circa 130 nelle canzoni più cariche, mentre a 120 FPS o meno ha margine. Se la frequenza cala, abbassala o disattivalo.",
          "Con DLSS, DLAA, FSR 3.1 o una risoluzione più bassa solo sulla scena 3D il bagliore attorno alle luci e gli sfondi sfocati vengono disegnati prima dell'upscaling, alla sua risoluzione d'ingresso, invece che dopo, a quella dello schermo. Costano molto meno su una scheda grafica modesta (una RTX A2000 in 4K con DLSS in Prestazioni è passata da 113 a 130 fotogrammi al secondo) e appaiono un po' più morbidi, perché l'upscaling li ingrandisce insieme al resto dell'immagine. Altrimenti non cambia nulla.",
          "Il gioco disegna il locale su due fotogrammi e DLSS cade nel secondo, così a un fotogramma breve ne segue uno lungo. Attivato, DLSS viene eseguito all'inizio del fotogramma successivo: i due fotogrammi durano più o meno lo stesso e il movimento appare più regolare. Il locale, il pubblico e la band appaiono una coppia di fotogrammi dopo (17 ms a 120 FPS); la pista delle note e l'HUD non vengono ritardati. Solo con l'upscaling di DLSS (non con DLAA), e non con la generazione di fotogrammi né con «Palco a frequenza piena» attivato.",
          "A ogni avvio il gioco mostra i suoi loghi mentre carica e poi il suo filmato introduttivo. Attivato, i loghi finiscono appena il gioco è caricato e il filmato introduttivo non viene riprodotto: l'avviso di salvataggio automatico e il menu principale arrivano subito.",
          "Aggiunge la voce «(debug menu)» al menu principale e Debug Menu al menu di pausa: il menu degli sviluppatori del gioco (Unlock All, Skip Into Song, Change Venue, Show Song Time, Play Credits, Add 100 Quickplay Stars, ...). I suoi testi sono in inglese, alcune voci non fanno nulla senza gli strumenti degli sviluppatori, e Unlock All e Add 100 Quickplay Stars cambiano il tuo salvataggio come giocare.",
          "Attivato, come sulla console, muovere la leva whammy su una nota lunga piega l'intonazione del tuo strumento. Disattivato, la nota mantiene la sua intonazione; la leva fa ancora ondeggiare la nota sulla pista e riempie ancora lo Star Power sulle note Star Power.",
          "In Guitar Hero World Tour lo Star Power faceva passare il tuo strumento in un'eco a tempo con il brano, un riverbero e un filtro passa alto, regolati per ogni strumento e per uno o più giocatori, fino alla fine dello Star Power. Warriors of Rock ha conservato quelle regolazioni ma alza solo il riverbero del locale. Attivato, lo Star Power suona come in World Tour; la band, il pubblico e la voce non cambiano.",
          "Disattivato, il pubblico viene nascosto durante le canzoni con il trucco Soundcheck del gioco: il locale, la band e le luci restano, così come le grida del pubblico.",
          "Attivato, come sulla console, una nota sbagliata o una pennata senza nota abbassano la traccia del tuo strumento finché non colpisci di nuovo una nota; il volume sotto dice quanto ne resta (0 % la silenzia). Disattivato, la tua traccia non cambia mai.",
          "Con una prospettiva diversa dal 100 % le note impiegano lo stesso tempo a percorrere la pista, quindi arrivano alla linea di battuta più lente sotto il 100 % (circa un quinto in meno al 75 %) e più veloci sopra. Attivato, il tempo sulla pista cambia con la prospettiva perché vi arrivino alla velocità della console: sotto il 100 % ogni nota resta visibile meno a lungo (in Esperto 1,18 s invece di 1,5 al 75 %; una pista più lunga lo restituisce), sopra il 100 % più a lungo. L'Hyperspeed del gioco si aggiunge come sempre. Con due o più giocatori le prospettive proprie delle loro piste rendono le note un po' più veloci che sulla console (4-7 % al 75 %). Disattivato, i tempi della console.",
          "Attivato, come sulla console, ogni nota colpita esplode in fiamme e scintille sulla linea di battuta. Disattivato, la nota scompare e basta, e la linea di battuta resta più tranquilla. L'esplosione blu dello Star Power ha il suo interruttore.",
          "Attivato, come sulla console, mentre il tuo Star Power è attivo ogni colpo esplode in blu sulla linea di battuta. Disattivato, durante lo Star Power i colpi non mostrano esplosioni; l'autostrada diventa comunque blu.",
          "Attivato, come sulla console, dalla linea di battuta escono scintille finché tieni una nota lunga, e le note aperte lunghe del basso brillano sull'autostrada. Disattivato, non si vede nessuna delle due; la nota, i suoi punti e la leva whammy non cambiano.",
          "Attivato, come sulla console, una nota aperta (o la cassa alla batteria) manda un'onda di luce sulla linea di battuta. Disattivato, l'onda non viene disegnata.",
          "I locali importati da GH5 e Band Hero riproducono l'animazione del palco del bis, con il suo suono, alla prima canzone, come nella carriera del loro gioco: il palco si trasforma davanti a te prima che inizi la canzone. Disattivata, il palco è già come dopo il bis dalla prima canzone e la canzone inizia con la solita intro breve; il suono del bis non viene riprodotto.",
          "Il testo del brano a schermo mentre suoni chitarra, basso o batteria, come in Clone Hero: la frase corrente e la successiva, senza microfono né punteggio. È la schermata dei testi del gioco stesso, mai attivata nella versione pubblicata. Non appare con un cantante nella band, con quattro giocatori né per i tuoi brani (Clone Hero, Rock Band).",
      },
      .choices = {
          "Dimensione della pista", "La dimensione della pista delle note.",
          "Larghezza della pista", "Più stretta o più larga, alla stessa altezza.",
          "Lunghezza della pista", "Le note viste prima, da più lontano.",
          "Prospettiva della pista", "Quanto è inclinata la pista: più piatta o più ripida.",
          "Stile della pista", "L'aspetto della pista dietro le note.",
          "Opacità della pista", "Quanto del locale si vede attraverso la pista.",
          "Volume dello strumento sugli errori", "Quanto resta forte la tua parte quando sbagli una nota.",
          "Dimensione del testo", "Quanto è grande il testo a schermo.",
          "Tolleranza al rilascio delle note lunghe", "Quanto una nota lunga perdona che lasci il suo tasto.",
          "Intensità della profondità di campo", "Quanto viene sfocato lo sfondo; 0 % la disattiva.",
          "Intensità della sfocatura di movimento", "Quanto sono lunghe le sue scie; 0 % la disattiva.",
          "Preset", "Predefinito è quello di Warriors of Rock; Casual e Preciso sono quelli di YARG.",
          "Finestra di colpo", "Dove si trova la finestra di una nota, e quanto è grande.",
          "Dimensione della finestra", "Prima e dopo insieme: quella fissa, o la più grande di YARG.",
          "Finestra minima", "La finestra di YARG tra le note più ravvicinate.",
          "Parte prima della nota", "Quanta parte della finestra viene prima della nota.",
          "Tolleranza di pennata", "Quanto una pennata aspetta i suoi tasti.",
          "Tolleranza di pennata senza nota", "Quanto una pennata aspetta che una nota entri nella finestra.",
          "Pennata a vuoto = overstrum", "Una pennata che non colpisce nulla interrompe la serie.",
          "Tolleranza HOPO", "Per quanto dopo un HOPO o un tap una pennata viene perdonata.",
          "Anti-ghosting", "Un tasto sbagliato prima di un HOPO richiede una pennata.",
          "Front-end infinito", "HOPO e tap premuti in anticipo contano quando entrano nella finestra.",
      },
      .choice_help = {
          "Rende la pista delle note più piccola o più grande, tutto nelle stesse proporzioni, verso il bordo inferiore dello schermo: le note, i bordi, il rock meter e l'indicatore di Star Power con essa. Più è piccola, più si vede il palco intorno e più le note sembrano lente: impiegano lo stesso tempo su una pista più corta. Vale per tutti i giocatori; con due o più si aggiunge la riduzione del gioco. 100 % è la dimensione della console.",
          "Rende la pista più stretta o più larga senza accorciarla. Note, pulsanti, note lunghe, corde ed effetti sulla linea di battuta si rimpiccioliscono o ingrandiscono con essa in modo uniforme, senza deformarsi, e i bordi si avvicinano o si allontanano con lei. Il rock meter e l'indicatore di Star Power mantengono la loro dimensione. Vale per tutti i giocatori, oltre alla dimensione. 100 % è la larghezza della console.",
          "Mostra ogni nota altrettanto prima, come in Clone Hero: la pista della console prosegue oltre la sua estremità lontana nella sua stessa prospettiva, quindi diventa un po' più alta e le note in più arrivano da più lontano, mentre ogni nota arriva alla linea di battuta alla stessa velocità. In Esperto una nota appare normalmente 1,5 s prima di suonarla; al 150 %, 2,25 s. Il tempo per colpire le note non cambia. Vale per tutti i giocatori. Con una prospettiva più piatta la parte in più occupa più schermo. 100 % è la pista della console.",
          "La prospettiva della pista, come se la telecamera guardasse da più in alto (sotto il 100 %: l'estremità lontana più larga e le sue note più grandi, si legge più pista) o da più in basso (sopra il 100 %: l'estremità lontana più stretta e più compressa). Le note impiegano lo stesso tempo a percorrere la pista, quindi sotto il 100 % si muovono più lente vicino alla linea di battuta (circa un quinto in meno al 75 %) e sopra il 100 % più veloci: l'interruttore sotto mantiene la velocità della console, oppure l'Hyperspeed del gioco lo compensa. La lunghezza sopra prosegue la stessa prospettiva. 100 % è quella della console.",
          "Scuro è la pista nera della community: l'immagine della pista diventa nera, così le note, le note lunghe e le linee risaltano.",
          "Sotto il 100 % il locale si vede attraverso la pista delle note: le note, le linee e i bordi restano opachi. 100 % è la pista opaca della console.",
          "Quando sbagli una nota o fai una pennata senza nota, il gioco silenzia la traccia del tuo strumento finché non colpisci di nuovo una nota. Qui scegli quanto ne resta: 0 % la silenzia come sulla console, 50 % la dimezza, 100 % la lascia com'era. Chitarra e basso; con due giocatori sulla stessa parte (ne condividono la traccia) cambia solo con 100 %. La batteria non cambia.",
          "La dimensione del testo a schermo: molto piccola (50 %), piccola (75 %), normale (100 %, quella del gioco) o grande (125 %). Resta centrato e alla stessa distanza dal bordo superiore.",
          "Come in Clone Hero: quando lasci il tasto di una nota lunga, la nota continua per questo tempo come se la tenessi ancora. Se la lasci un attimo prima per raggiungere la nota successiva, o sollevi un dito per un istante, la nota lunga non si interrompe; se premi di nuovo il tasto entro questo tempo, continua; se la nota finisce entro questo tempo, conta come tenuta fino alla fine. Mentre perdona, la nota continua a dare punti come se la tenessi (al massimo questo tempo ogni volta). Disattivata, come sulla console, una nota lunga finisce nel momento in cui la lasci.",
          "Sfoca lo sfondo in alcune inquadrature e dietro i menu e il menu di pausa, come l'obiettivo di una telecamera. Quanta parte della copia sfocata viene mescolata in ciò che è fuori fuoco. 100 % è l'intensità della console; 75, 50 e 25 % ne mescolano meno e lo sfondo resta più nitido. Il fuoco resta dove ogni inquadratura lo mette. Allo 0 % è disattivata: tutto resta nitido.",
          "Sfoca la scena 3D lungo i movimenti della telecamera e i movimenti rapidi della band, come l'otturatore di una telecamera; non ai cambi di inquadratura. La lunghezza delle scie della sfocatura di movimento: 100 % è quella del gioco. Sopra i 60 FPS il palco si muove meno da un fotogramma al successivo, quindi le scie sono più corte che sulla console; 150 % o 200 % le avvicinano a 120 FPS o più. Scie molto lunghe possono apparire come copie separate di ciò che si muove. Allo 0 % è disattivata: la scena resta nitida in movimento e la scheda grafica salta il passaggio che misura il movimento.",
          "Come il gioco giudica le note di chitarra e basso. Predefinito è quello di Warriors of Rock con un difetto corretto: sulla console la finestra di una nota, ridotta quando le note sono ravvicinate, poteva chiudersi prima che la nota raggiungesse la linea; qui resta intorno alla nota. Casual (il Casual di YARG) mantiene l'intera finestra del gioco anche tra note ravvicinate e perdona di più: una tolleranza di pennata più lunga, una pennata dopo un HOPO ignorata, e l'infinite front-end. Preciso (il Precision di YARG) restringe la finestra da 120 ms fino a 40 ms tra note ravvicinate, e conta contro di te i tasti fantasma e le pennate a vuoto. Personalizzato ti lascia regolare ogni riga qui sotto, partendo dal preset che avevi.",
          "WoR, centrata: le dimensioni del gioco (116 ms prima, 100 ms dopo, più piccole tra note ravvicinate) poste intorno alla nota. WoR (console): esattamente come sulla console, dove una finestra ridotta poteva chiudersi prima della nota. WoR, intera: 116 ms prima e 100 ms dopo, mai più piccola. Fissa: la dimensione qui sotto, divisa secondo la parte prima della nota. Dinamica (YARG): la finestra di YARG, la dimensione qui sotto tra note lontane, fino alla finestra minima tra le più ravvicinate.",
          "L'intera finestra, prima e dopo insieme, in millisecondi: i 140 ms di YARG sono 70 prima della nota e 70 dopo (con una parte prima del 50 %). Con Fissa è la dimensione della finestra; con Dinamica (YARG), la più grande. Le finestre WoR non la usano.",
          "Con Dinamica (YARG), la dimensione della finestra tra le note più ravvicinate; cresce verso la dimensione della finestra man mano che le note si allontanano. Le altre finestre non la usano.",
          "Quanta parte di una finestra Fissa o Dinamica (YARG) viene prima della nota: 50 % la divide in parti uguali, di più ti fa suonare prima. Le finestre WoR non la usano.",
          "Quando dai una pennata con una nota nella finestra, il gioco aspetta così a lungo i tasti giusti: una pennata un attimo prima di finire un accordo lo colpisce ancora. Quella di Warriors of Rock è di 34 ms.",
          "Sulla console una pennata senza note nella finestra è subito un overstrum (0 ms). Con una tolleranza, una pennata così anticipata aspetta così a lungo che la nota entri nella finestra, e la colpisce se i tuoi tasti sono giusti.",
          "Sulla console una pennata che ha aspettato i suoi tasti senza colpire nulla scade e basta, senza penalità; solo una pennata senza note nella finestra è un overstrum. Attivato, come in YARG, interrompe la serie come un overstrum.",
          "Quando colpisci un HOPO o un tap senza pennata, la prima pennata entro questo tempo non è mai un overstrum, come in YARG; se i suoi tasti corrispondono alla nota successiva, la colpisce comunque. Se colpisci la nota in anticipo, il tempo conta dal suo battito. Quella di Warriors of Rock, sempre attiva, ignora solo una pennata degli stessi tasti, per il resto della finestra di quella nota.",
          "Come in YARG: premere un tasto sbagliato, più alto di quelli che tenevi, mentre un HOPO o un tap è nella finestra (un tasto fantasma), fa sì che quella nota richieda una pennata: non puoi più suonarla con un hammer-on. Rilasciare un tasto non è mai un tasto fantasma. Disattivato, come sulla console, i tasti sbagliati non costano nulla.",
          "Come in Clone Hero e YARG: se tieni il tasto di una nota hammer-on, pull-off o tap prima che arrivi alla linea di battuta, conta appena entra nella finestra di colpo, senza premerlo di nuovo al momento giusto. Il resto è del gioco: un hammer-on richiede sempre la nota prima colpita, una nota pennata la sua pennata, e una nota mancata o una pennata senza nota lo cancella, quindi dopo un errore premi di nuovo. Solo la prima nota nella finestra si colpisce così, come in YARG: i tasti tenuti per una nota successiva aspettano che siano suonate quelle prima. Disattivato, come sulla console, il tasto va premuto mentre la nota è nella finestra.",
      },
      .choice_values = {{{}, {}, {}, {}, {"Originale", "Scuro"}, {}, {"Muto"}, {"Molto piccola", "Piccola", "Normale", "Grande"}, {"Disattivata"}, {"0 % (disattivata)"}, {"0 % (disattivata)"}, {"Predefinito (WoR)", "Casual", "Preciso", "Personalizzato"}, {"WoR, centrata", "WoR (console)", "WoR, intera", "Fissa", "Dinamica (YARG)"}, {}, {}, {}, {}, {}, {"Disattivato", "Attivato"}, {"Quella di WoR"}, {"Disattivato", "Attivato"}, {"Disattivato", "Attivato"}}},
      .done_title = "Il palco è tuo!",
      .done_text = "Il gioco è stato installato. Vai a suonare subito o controlla prima le impostazioni dello schermo, grafiche e "
                   "dei tuoi strumenti; potrai sempre cambiarle nel launcher.",
      .dlc_where = "Il gioco mostra i brani nella scaletta di Partita veloce+.",
      .extracting_title = "Accordiamo il palco",
      .extracting_text = "Stiamo estraendo il gioco. Può richiedere qualche minuto; non chiudere il launcher.",
      .keyboard_tap_title = "Plettrata alla pressione di un tasto",
      .keyboard_tap_hint = "Ogni tasto della chitarra plettra quando lo premi; i tasti premuti a meno di 20 ms l'uno dall'altro sono un accordo, una sola plettrata.",
      .part_instrument = "Chitarra",
      .part_vocals = "Voce",
      .preset_values = {"Si riduce con la distanza"},
  };
  switch (language) {
    case 3:
      return kGerman;
    case 4:
      return kFrench;
    case 5:
      return kSpanish;
    case 6:
      return kItalian;
    default:
      return kEnglish;
  }
}


namespace {

// The frets' colors (the mockup's) and the chips' text colors.
constexpr uint32_t kGreen = 0x3FAE5F;
constexpr uint32_t kRed = 0xD9443A;
constexpr uint32_t kYellow = 0xE8C547;
constexpr uint32_t kBlue = 0x3E82D6;
constexpr uint32_t kOrange = 0xEB8A35;
constexpr uint32_t kGrey = 0x2A2A30;
constexpr uint32_t kOnFret = 0x0E0E10;
constexpr uint32_t kOnGrey = 0xC9C9D0;
constexpr uint32_t kOnStarPower = 0xC5DC3A;

// One language's words for the guitar's functions.
struct ControlWords {
  const char* frets;
  const char* strum_group;
  const char* menus;
  const char* green;
  const char* red;
  const char* yellow;
  const char* blue;
  const char* orange;
  const char* strum_up;
  const char* strum_down;
  const char* whammy;
  const char* whammy_chip;
  const char* dpad_up;
  const char* dpad_down;
  const char* right_stick;
};

// The game's guitar on the Xbox 360 controller (what the game reads from a guitar, and from a controller or the
// keyboard reported as one, src/startup.cpp's gamepad_subtype): the frets on A, B, Y, X and LB, strumming on the
// D-pad, the whammy bar on the right stick, Star Power on Back. Back is Star Power in the menus too, so it is listed
// once.
std::vector<GameControlGroup> Guitar(const ControlWords& w) {
  return {
      {w.frets,
       {
           {int(Bind::kA), "", kGreen, kOnFret, w.green},
           {int(Bind::kB), "", kRed, kOnFret, w.red},
           {int(Bind::kY), "", kYellow, kOnFret, w.yellow},
           {int(Bind::kX), "", kBlue, kOnFret, w.blue},
           {int(Bind::kLeftShoulder), "", kOrange, kOnFret, w.orange},
       }},
      {w.strum_group,
       {
           {int(Bind::kDpadUp), "\xE2\x86\x91", kGrey, kOnGrey, w.strum_up, w.dpad_up},
           {int(Bind::kDpadDown), "\xE2\x86\x93", kGrey, kOnGrey, w.strum_down, w.dpad_down},
           {int(Bind::kRStickRight), w.whammy_chip, kGrey, kOnGrey, w.whammy, w.right_stick},
           {int(Bind::kBack), "SP", kGrey, kOnStarPower, "Star Power"},
       }},
      {w.menus,
       {
           {int(Bind::kStart), "START", kGrey, kOnGrey, "Start"},
       }},
  };
}

// One language's words for the drums' functions.
struct DrumWords {
  const char* pads;
  const char* kick_group;
  const char* menus;
  const char* red;
  const char* yellow_cymbal;
  const char* yellow_pad;
  const char* blue;
  const char* orange;
  const char* green;
  const char* kick;
  const char* kick_chip;
  const char* dpad_up;
  const char* dpad_down;
};

// The game's drums on the Xbox 360 controller, in the highway's order (GH Metallica's): a Guitar Hero kit's pads on B,
// Y, X and A, its orange cymbal on RB and its kick pedal on LB; a Rock Band kit (four lanes) has no orange. Star Power on
// Back; the menus on the D-pad and Start.
std::vector<GameControlGroup> Drums(const DrumWords& w, bool four) {
  std::vector<GameControl> pads = {
      {int(Bind::kB), "", kRed, kOnFret, w.red},
      {int(Bind::kY), "", kYellow, kOnFret, four ? w.yellow_pad : w.yellow_cymbal},
      {int(Bind::kX), "", kBlue, kOnFret, w.blue},
  };
  if (!four) pads.push_back({int(Bind::kRightShoulder), "", kOrange, kOnFret, w.orange});
  pads.push_back({int(Bind::kA), "", kGreen, kOnFret, w.green});
  return {
      {w.pads, pads},
      {w.kick_group,
       {
           {int(Bind::kLeftShoulder), w.kick_chip, kGrey, kOnGrey, w.kick},
           {int(Bind::kBack), "SP", kGrey, kOnStarPower, "Star Power"},
       }},
      {w.menus,
       {
           {int(Bind::kDpadUp), "\xE2\x86\x91", kGrey, kOnGrey, w.dpad_up, w.dpad_up},
           {int(Bind::kDpadDown), "\xE2\x86\x93", kGrey, kOnGrey, w.dpad_down, w.dpad_down},
           {int(Bind::kStart), "START", kGrey, kOnGrey, "Start"},
       }},
  };
}

}  // namespace

const std::vector<GameControlGroup>& GameDrumControlsFor(uint32_t language, bool four_lanes) {
  static const DrumWords kEnglish{"Drums \xC2\xB7 Pads", "Drums \xC2\xB7 Kick and Star Power", "Menus", "Red pad",
                                  "Yellow cymbal", "Yellow pad", "Blue pad", "Orange cymbal", "Green pad",
                                  "Kick pedal", "KICK", "D-pad up", "D-pad down"};
  static const DrumWords kGerman{"Schlagzeug \xC2\xB7 Pads", "Schlagzeug \xC2\xB7 Bass und Star Power", "Menüs",
                                 "Rotes Pad", "Gelbes Becken", "Gelbes Pad", "Blaues Pad", "Oranges Becken",
                                 "Grünes Pad", "Bassdrum-Pedal", "BASS", "Steuerkreuz hoch", "Steuerkreuz runter"};
  static const DrumWords kFrench{"Batterie \xC2\xB7 Pads", "Batterie \xC2\xB7 Grosse caisse et Star Power", "Menus",
                                 "Pad rouge", "Cymbale jaune", "Pad jaune", "Pad bleu", "Cymbale orange", "Pad vert",
                                 "Pédale de grosse caisse", "GC", "Croix haut", "Croix bas"};
  static const DrumWords kSpanish{"Batería \xC2\xB7 Pads", "Batería \xC2\xB7 Bombo y Star Power", "Menús",
                                  "Pad rojo", "Platillo amarillo", "Pad amarillo", "Pad azul", "Platillo naranja",
                                  "Pad verde", "Pedal del bombo", "BOMBO", "Cruceta arriba", "Cruceta abajo"};
  static const DrumWords kItalian{"Batteria \xC2\xB7 Pad", "Batteria \xC2\xB7 Cassa e Star Power", "Menu",
                                  "Pad rosso", "Piatto giallo", "Pad giallo", "Pad blu", "Piatto arancione",
                                  "Pad verde", "Pedale della cassa", "CASSA", "Croce su", "Croce giù"};
  const DrumWords& words = language == 3   ? kGerman
                           : language == 4 ? kFrench
                           : language == 5 ? kSpanish
                           : language == 6 ? kItalian
                                           : kEnglish;
  // Built once per language and kind of kit.
  static std::vector<GameControlGroup> built[7][2];
  static bool done[7][2] = {};
  const uint32_t index = language < 7 ? language : 1;
  if (!done[index][four_lanes]) {
    built[index][four_lanes] = Drums(words, four_lanes);
    done[index][four_lanes] = true;
  }
  return built[index][four_lanes];
}

const std::vector<GameControlGroup>& GameControlsFor(uint32_t language) {
  static const std::vector<GameControlGroup> kEnglish = Guitar({
      "Guitar \xC2\xB7 Frets", "Guitar \xC2\xB7 Strum and effects", "Menus", "Green fret", "Red fret", "Yellow fret",
      "Blue fret", "Orange fret", "Strum up", "Strum down", "Whammy bar", "WHAM", "D-pad up", "D-pad down",
      "Right stick"});
  static const std::vector<GameControlGroup> kGerman = Guitar({
      "Gitarre \xC2\xB7 Bünde", "Gitarre \xC2\xB7 Anschlag und Effekte", "Menüs", "Grüner Bund", "Roter Bund",
      "Gelber Bund", "Blauer Bund", "Oranger Bund", "Anschlag hoch", "Anschlag runter", "Whammy-Hebel", "WHAM",
      "Steuerkreuz hoch", "Steuerkreuz runter", "Rechter Stick"});
  static const std::vector<GameControlGroup> kFrench = Guitar({
      "Guitare \xC2\xB7 Frettes", "Guitare \xC2\xB7 Grattage et effets", "Menus", "Frette verte", "Frette rouge",
      "Frette jaune", "Frette bleue", "Frette orange", "Grattage haut", "Grattage bas", "Levier de vibrato", "VIBR",
      "Croix haut", "Croix bas", "Stick droit"});
  static const std::vector<GameControlGroup> kSpanish = Guitar({
      "Guitarra \xC2\xB7 Trastes", "Guitarra \xC2\xB7 Rasgueo y efectos", "Menús", "Traste verde", "Traste rojo",
      "Traste amarillo", "Traste azul", "Traste naranja", "Rasgueo arriba", "Rasgueo abajo", "Palanca de trémolo",
      "TRÉM", "Cruceta arriba", "Cruceta abajo", "Stick derecho"});
  static const std::vector<GameControlGroup> kItalian = Guitar({
      "Chitarra \xC2\xB7 Tasti", "Chitarra \xC2\xB7 Plettro ed effetti", "Menu", "Tasto verde", "Tasto rosso",
      "Tasto giallo", "Tasto blu", "Tasto arancione", "Plettrata su", "Plettrata giù", "Leva del vibrato", "VIBR",
      "Croce su", "Croce giù", "Levetta destra"});
  switch (language) {
    case 3:
      return kGerman;
    case 4:
      return kFrench;
    case 5:
      return kSpanish;
    case 6:
      return kItalian;
    default:
      return kEnglish;
  }
}

}  // namespace launcher::game
