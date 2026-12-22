# StrayClawd: a desktop pet for Windows

<p align="center">
  <img src="art/claude-wink-transparent.png" alt="StrayClawd, a pixel crab desktop pet for Windows, winks with a heart" width="200">
</p>

StrayClawd is a free desktop pet (a screen mate, or virtual pet) for Windows 10 and 11, in
the spirit of the old [Screen Mate Poo](https://github.com/lwu309/Scmpoo), eSheep and
Shimeji: the small orange pixel crab of Claude appears at random from behind one of your
windows, sits on its title bar, types on a tiny keyboard and does small cute things, then
hides again.

<p align="center">
  <img src="art/strayclawd.gif" alt="StrayClawd desktop pet animations: peeking, typing, dancing, riding a broom, a flower that explodes, a skateboard fall and a rocket takeoff" width="280">
</p>

## Download

Latest version: [StrayClawd 0.3](https://github.com/dwerbin/strayclawd/releases/tag/v0.3).
Download [`clawdmate.exe`](https://github.com/dwerbin/strayclawd/releases/download/v0.3/clawdmate.exe)
and run it. One small file, no install, Windows 10/11 x64. The crab shows up after 3 s; right
click its tray icon for the menu. Run it again for more crabs. Older versions are on the
[releases page](https://github.com/dwerbin/strayclawd/releases).

## Features

- Lives on your window title bars and on the taskbar; follows a window when you move it and
  falls when it closes.
- More than 30 animations: typing, dancing, sleeping, DIY, painter, wizards, cooking,
  fishing, juggling, a plant that grows and explodes, skateboard, rocket, yoga, cleaning, a
  portal gun, climbing onto a higher window, rubber duck debugging, a stack overflow, coffee on
  the keyboard, a merge conflict and more (see the [gallery](#gallery)).
- Reacts to the mouse: stares at the cursor, chases it, waves at it, gets dizzy.
- Drag and throw it; it lands on the next window below.
- Run it several times for several crabs. When two crabs are close, they play together: talk,
  toast, cook, juggle, dance, high five, build a big rocket, fix a huge leaking bomb, fight
  with light sabers, pray to Saint Algo, tug of war, ping pong, chess, picnic, seesaw, deploy
  on a Friday... Three crabs can build a pyramid, play in a band, hold a stand-up meeting,
  review code or dance a conga.
- Configure the chance of each animation, or turn it off.
- Time of day and seasons: coffee in the morning, nightcap at night; in winter a blue beanie,
  ice skating and a snowman; now and then a Santa hat before Christmas and a witch hat at
  Halloween.
- Tiny and light: one exe, no install, no external library.

## Build

Needs Visual Studio 2026 (or Build Tools 2026) with the C++ x64 tools, and CMake.

```
build.cmd
```

Output: `build\clawdmate.exe`. `build.cmd` finds MSVC with vswhere. If vcvars does not find
the Windows SDK (missing registry entry), it takes the newest SDK found under
`C:\Program Files (x86)\Windows Kits\10`.

## Run

Start `build\clawdmate.exe`. The crab shows up after 3 s, then at random times.
Start the exe again to add another crab: each one has its own tray icon. A crab never uses
another crab as a surface.

Tray icon (right click):

- Show now / Hide
- Type along with me / Today is a party day
- Frequency: Rare (5-15 min), Normal (1-5 min), Often (20-60 s)
- Pause
- Start with Windows (`HKCU\Software\Microsoft\Windows\CurrentVersion\Run\StrayClawd`)
- Configure...: one row per animation. The checkbox turns it on or off. Select one or more
  rows and move the slider to set their weight. Activities and duos: the chance of a row is
  its weight divided by the total of its group. Events (parachute, side peek, shy peek,
  stare, chase, duo) are a percent. OK saves and updates all the running crabs.
  Test (or a double click on a row) plays that animation now, without closing the dialog.
  A duo or trio starts with the nearest crabs on the same edge (up to about 400 px away); a
  "?" means no crab is there or it is busy, or (portal gun, climb) that no window fits.
- Quit

Double click on the tray icon = Show now. Right click on the crab opens the same menu.
Settings are stored in `HKCU\Software\StrayClawd` (the animations in its `Animations` subkey).

## What the crab does

- Peeks from behind the top edge of a window (or from behind its left/right side), looks
  around, sometimes gets shy and goes back, otherwise climbs out with a hop.
- Then 4 to 8 activities: typing on a keyboard (code glyphs pop up), walking along the edge,
  waving at the mouse, following the mouse with its eyes, dancing, sleeping (wakes up when
  the mouse comes close), thinking, sneezing.
- Short special animations, picked at random among the activities:
  - DIY: puts on a hard hat, climbs a small ladder and hammers; the ladder vanishes and he
    falls down, dizzy for a moment.
  - Painter: beret and brush; he looks toward the wallpaper and paints a small copy of your
    real wallpaper on an easel.
  - Magician: top hat and wand; shooting stars, then a bow.
  - Young wizard: round glasses, a scar and a red and gold scarf; he casts red and gold
    spells with his wand, then takes a short ride on a broom.
  - Grey wizard: pointed grey hat, long white beard and a staff; the staff lights up, he
    strikes the ground, then sends fireworks into the sky.
  - Cook: chef toque and a frying pan; vegetables jump in the pan, steam rises.
  - Fishing from the window edge: the line goes down into the window; a fish or an old boot.
  - Reading with glasses, the book held up in front of him, turning pages.
  - Juggling three balls; sometimes one falls on his head.
  - Watering a small plant. It grows one step per watering: a flower at step 4, a big
    flower at step 5. At step 6 the flower explodes; he is dizzy for a moment, and the
    plant starts again from an empty pot.
  - Fitness: push-ups, then a barbell, with sweat drops.
  - Skateboard along the edge, over a long distance, with a jump at the end. If he reaches
    the end of the window, he rolls on in the air, stops, looks down, sees there is nothing
    under his feet and falls in a panic, cartoon style.
  - Rain: he opens an umbrella; the drops splash on it and run off its edges, so he stays
    dry. Then a rainbow appears.
  - Rocket: he builds a small rocket next to him with a hammer, jumps on it (seen from the
    back, so no eyes), counts down 3, 2, 1, and takes off; he leaves the screen by the top and comes back later.
  - Dusting: a feather duster, on one side then the other; the dust makes him sneeze.
  - Sweeping: he walks along the edge with a broom and pushes a growing pile of dust, then
    sweeps it over the edge and wipes his brow.
  - Yoga: he unrolls a mat and puts on a headband; arms up while breathing, the tree pose
    (he almost loses his balance), the warrior pose, then he floats above the mat in a lotus
    pose. He greets you with a heart and rolls the mat up.
  - Portal gun (white, with three black prongs and a glowing core): he aims at the top of
    another window out of reach (higher up, or far away) and shoots a blue portal there, then
    an orange portal on the edge next to him. He jumps into the orange one, comes out of the
    blue one on the other window, and blows on his gun.
  - Climb: when a window just a bit higher (6 to 28 px of crab art) stands next to his edge,
    he walks to its side, climbs it with a lot of effort and stands on top.
  - Rubber duck debugging: a rubber duck pops up next to him; he explains his problem to it
    with "..." bubbles, the duck quacks once, a light bulb turns on above his head and he
    types fast while the duck nods.
  - Stack overflow: he throws plates onto a pile that grows higher than him and starts to
    wobble; it falls down in a rain of plates and he is dizzy for a moment.
  - Coffee on the keyboard: a sip, then he types and knocks his mug over; coffee runs onto the
    keyboard, sparks fly, "OOPS". He dries it with a pink hair dryer, presses one key, and it
    works.
  - Merge conflict: one sheet in each claw, green `<` and red `>`; he scratches his head,
    pushes them together (they do not line up), tapes them anyway and holds up the result:
    "MERGED".
- Time of day: coffee in the morning (6-11 h), yawns after lunch and in the evening, more
  sleep and a nightcap at night (21-6 h).
- Seasons: each time he shows up, he picks an outfit at random, so he does not wear it all the
  time. Party hat and confetti on 1 January and on your party day (tray: "Today is a party
  day"): 60 %. Santa hat and white beard from 10 to 26 December: 20 % (40 % on 24 and 25
  December). Blue beanie from December to February: 35 %. Witch hat from 24 to 31 October:
  35 %. Snow falls on half of his visits in winter.
- Winter only (December to February):
  - Ice skating: he glides along the title bar on skates, spins, then glides back.
  - Snowman: he rolls a ball of snow, stacks the body and the head, adds the eyes, the
    carrot nose, the stick arms, a scarf and a top hat. The snowman waves back at him, then
    vanishes in a puff of snow.
- He sits more often on the window you are using.
- Sometimes, when the cursor comes near and just above him, he chases it along the edge and
  jumps to catch it.
- "Type along with me" (tray, off by default): when you type, he types with you, one claw
  per key press. It uses a low-level keyboard hook that only counts key presses; it never
  reads which key.
- Sometimes, when the cursor comes near, he stops and stares at it. Not every time: 30 %
  chance, then a pause of 15-30 s. If you circle the cursor around him while he stares, he
  gets dizzy.
- Sometimes (15 % of the visits) he arrives by parachute from the top of a screen down to
  the taskbar.
- If another window covers him for 2 s, he leaves and comes back elsewhere a bit later.
- Waves goodbye and slides back behind the window.
- If no window edge is free (for example a maximized window), it uses the top of the taskbar.
- Follows the window when you move it. Falls when the window is minimized or closed.
- Click: hop with hearts, happy wiggle, or it runs away.
- Drag and drop: grab it, throw it; it lands on the first window top edge below, or on the
  taskbar.

## Two crabs together

When two crabs sit on the same edge, not too far from each other, one of them sometimes
asks the other for a duo (40 % per activity by default, then a pause of 20-40 s). They
walk to each other, then:

- Look at each other, wave at each other.
- Talk: "..." speech bubbles above their heads, each one in turn, then they laugh.
- Juggle together: the balls fly from one crab to the other.
- Cook together: chef toques and a pot between them; one stirs, the other throws in the
  vegetables.
- Build the big rocket (tech 2, a Saturn V look-alike about three crabs high): one crab
  plants a "/!\" danger sign, both hammer, the rocket grows stage by stage, countdown, and
  both fly away holding on to it.
- Fix a huge leaking atomic bomb: a puddle of neon green liquid grows on the ground; one
  crab tinkers with a wrench and sweats, the other sips from a mug and says "THIS IS
  FINE.". Then the bomb rattles and explodes like in a comic: flash, spiky starburst with a
  big "BOOM!", then round puffs of smoke that shrink away. Both crabs are gone.
- Toast with their mugs.
- Scheme: sly eyes, whispers, claws rubbed together, then they look at you.
- Light saber duel: blue against red, with sparks when the blades cross.
- Boost: one crab gives the other a leg up onto a window above (only when there is one).
- Dance together, mirrored.
- Pray to Saint Algo: occult robes with glowing eyes, an altar with candles and a floating
  golden `{ }`.
- High five: they crouch, jump, and slap their claws together at the top of the jump.
- Tug of war: a rope with a red mark, both pull and lean; then one crab yanks, the other
  falls dizzy and the winner cheers.
- Ping pong: a green table with a net, red paddles, the ball bounces on the table; about
  twelve hits, then one crab misses and shows a "?".
- Rock paper scissors: "1, 2, 3", each shows its sign in a bubble; the winner jumps, the
  loser sulks.
- Selfie: one crab holds up a phone, flash, then both look at the picture.
- Pair programming: one types on its keyboard, a red bug shows up, the other points at it,
  more typing, then a green check.
- Pillow fight: pillows and feathers, then both lie on the ground laughing.
- Leapfrog: they jump over each other along the edge, then come back.
- Mirror: one moves its claws, the other copies it, until it gets one move wrong.
- Picnic: a checked cloth, a basket, sandwiches eaten bite by bite, and an ant that steals
  a crumb.
- Chess: a small table and board, "..." while thinking, then one crab flips the board.
- Seesaw: up and down on a plank; then one jumps hard and the other flies off the screen.
- Deploy on Friday: one crab presses the big red button under a "DEPLOY" sign; alarm, smoke
  and panic, while the other sips its mug.

## Three crabs together

When three crabs are on the same edge, the one that asks invites the two others. Both must
accept, or nothing starts. Each crab gets a place in the row (left, middle, right) from where
it stands.

- Pyramid: two crabs at the bottom, the third climbs on their backs and waves; it wobbles,
  and they all fall.
- Band: guitar, drums and a singer with a microphone, notes in the air.
- Stand-up meeting: a whiteboard with sticky notes, each one talks in turn, one falls asleep,
  one adds a sticky note.
- Saint Algo ritual: robes, the high priest stands on the altar, a red demon `{ }` shows up
  and answers with a "?".
- Code review: the one in the middle types on its keyboard; one says "LGTM", the other finds a
  red "!".
- Conga line: the three dance in a line along the edge, turn around and come back.

The crabs find each other by their window class and talk with window messages (ask, accept,
decline, end). The one that asks leads: it sends the meeting point, the walk time (and for
three crabs, each crab's place), and draws the shared props (pot, rocket, bomb, altar, sign,
balls, rope, picnic, chess board, seesaw, button, bike, whiteboard). The big props do not fit
in a crab window: the leader draws them in a second click-through window, kept just below
the crabs. If one of them is dragged, clicked or hidden, the others stop too.

## How it works

Pure Win32 + GDI, C++20, no external library.

- `src/Mate.cpp`: layered window (`UpdateLayeredWindow`, per-pixel alpha), the state machine
  and the activities. To "come from behind" a window, the crab window is put just below the
  target window in the z-order (`SetWindowPos(crab, target)`), then slides up: Windows draws
  the real window over the hidden part. Once out, it is kept just above the target.
- `src/Canvas.cpp`: the crab is drawn in code, pixel by pixel, from a `Pose` (eyes, claws,
  legs, body). Scale 4 at 100 % DPI, per-monitor DPI aware.
- `src/Scanner.cpp`: `EnumWindows` + DWM frame bounds, in z-order, to find visible edges.
- `src/Tray.cpp`, `src/Settings.cpp`: tray icon, menu, registry.
- `src/ConfigDialog.cpp`: the Configure dialog (list view and slider).

## Gallery

<table>
  <tr>
    <td align="center"><img src="art/poses/peek.png" alt="Peek" width="168"><br>Peek</td>
    <td align="center"><img src="art/poses/typing.png" alt="Typing" width="168"><br>Typing</td>
    <td align="center"><img src="art/poses/wave.png" alt="Wave" width="168"><br>Wave</td>
    <td align="center"><img src="art/poses/dance.png" alt="Dance" width="168"><br>Dance</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/sleep.png" alt="Sleep" width="168"><br>Sleep</td>
    <td align="center"><img src="art/poses/think.png" alt="Think" width="168"><br>Think</td>
    <td align="center"><img src="art/poses/diy.png" alt="DIY on a ladder" width="168"><br>DIY on a ladder</td>
    <td align="center"><img src="art/poses/painter.png" alt="Painter" width="168"><br>Painter</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/magician.png" alt="Magician" width="168"><br>Magician</td>
    <td align="center"><img src="art/poses/young_wizard.png" alt="Young wizard" width="168"><br>Young wizard</td>
    <td align="center"><img src="art/poses/broom.png" alt="Young wizard on a broom" width="168"><br>Young wizard on a broom</td>
    <td align="center"><img src="art/poses/grey_wizard.png" alt="Grey wizard" width="168"><br>Grey wizard</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/cook.png" alt="Cook" width="168"><br>Cook</td>
    <td align="center"><img src="art/poses/fishing.png" alt="Fishing: a fish" width="168"><br>Fishing: a fish</td>
    <td align="center"><img src="art/poses/old_boot.png" alt="Fishing: an old boot" width="168"><br>Fishing: an old boot</td>
    <td align="center"><img src="art/poses/reading.png" alt="Reading" width="168"><br>Reading</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/juggling.png" alt="Juggling" width="168"><br>Juggling</td>
    <td align="center"><img src="art/poses/watering.png" alt="Watering the plant" width="168"><br>Watering the plant</td>
    <td align="center"><img src="art/poses/flower_boom.png" alt="Watering: the flower explodes" width="168"><br>Watering: the flower explodes</td>
    <td align="center"><img src="art/poses/dusting.png" alt="Dusting" width="168"><br>Dusting</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/sweeping.png" alt="Sweeping" width="168"><br>Sweeping</td>
    <td align="center"><img src="art/poses/yoga_tree.png" alt="Yoga: tree pose" width="168"><br>Yoga: tree pose</td>
    <td align="center"><img src="art/poses/yoga_lotus.png" alt="Yoga: floating lotus" width="168"><br>Yoga: floating lotus</td>
    <td align="center"><img src="art/poses/fitness.png" alt="Fitness" width="168"><br>Fitness</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/skateboard.png" alt="Skateboard" width="168"><br>Skateboard</td>
    <td align="center"><img src="art/poses/off_the_edge.png" alt="Skateboard: off the edge" width="168"><br>Skateboard: off the edge</td>
    <td align="center"><img src="art/poses/umbrella.png" alt="Rain" width="168"><br>Rain</td>
    <td align="center"><img src="art/poses/rainbow.png" alt="Rainbow" width="168"><br>Rainbow</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/coffee.png" alt="Coffee" width="168"><br>Coffee</td>
    <td align="center"><img src="art/poses/parachute.png" alt="Parachute" width="168"><br>Parachute</td>
    <td align="center"><img src="art/poses/rocket_build.png" alt="Rocket: building" width="168"><br>Rocket: building</td>
    <td align="center"><img src="art/poses/rocket_launch.png" alt="Rocket: takeoff" width="168"><br>Rocket: takeoff</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/dizzy.png" alt="Dizzy" width="168"><br>Dizzy</td>
    <td align="center"><img src="art/poses/santa.png" alt="December" width="168"><br>December</td>
    <td align="center"><img src="art/poses/witch.png" alt="Halloween" width="168"><br>Halloween</td>
    <td align="center"><img src="art/poses/party.png" alt="Party day" width="168"><br>Party day</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/portal.png" alt="Portal gun: two portals" width="168"><br>Portal gun</td>
    <td align="center"><img src="art/poses/climb.png" alt="Climbing onto a higher window" width="168"><br>Climb</td>
    <td align="center"><img src="art/poses/rubber_duck.png" alt="Explaining a problem to a rubber duck" width="168"><br>Rubber duck</td>
    <td align="center"><img src="art/poses/rubber_duck_idea.png" alt="Rubber duck: a light bulb turns on" width="168"><br>Rubber duck: the idea</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/stack_overflow.png" alt="A wobbling pile of plates" width="168"><br>Stack overflow</td>
    <td align="center"><img src="art/poses/coffee_spill.png" alt="Coffee spilled on the keyboard: OOPS" width="168"><br>Coffee on the keyboard</td>
    <td align="center"><img src="art/poses/hair_dryer.png" alt="Drying the keyboard with a hair dryer" width="168"><br>Hair dryer</td>
    <td align="center"><img src="art/poses/merge_conflict.png" alt="Merge conflict: two sheets that do not match" width="168"><br>Merge conflict</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/merged.png" alt="Two sheets taped together: MERGED" width="168"><br>Merged</td>
    <td align="center"><img src="art/poses/winter_beanie.png" alt="Winter: a blue beanie" width="168"><br>Winter beanie</td>
    <td align="center"><img src="art/poses/ice_skating.png" alt="Ice skating in a blue beanie" width="168"><br>Ice skating</td>
    <td align="center"><img src="art/poses/snowman.png" alt="A snowman with a top hat waves at the crab" width="168"><br>Snowman</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/duo_talk.png" alt="Two crabs talking" width="168"><br>Duo: talk</td>
    <td align="center"><img src="art/poses/duo_toast.png" alt="Two crabs toasting with mugs" width="168"><br>Duo: toast</td>
    <td align="center"><img src="art/poses/duo_cook.png" alt="Two crabs cooking" width="168"><br>Duo: cook</td>
    <td align="center"><img src="art/poses/duo_highfive.png" alt="Two crabs jump and high five in the air" width="168"><br>Duo: high five</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/duo_saber.png" alt="Two crabs in a light saber duel" width="168"><br>Duo: light sabers</td>
    <td align="center"><img src="art/poses/duo_boost.png" alt="A crab gives the other a leg up" width="168"><br>Duo: boost</td>
    <td align="center"><img src="art/poses/duo_pray.png" alt="Two cultist crabs pray to Saint Algo" width="168"><br>Duo: Saint Algo</td>
  </tr>
  <tr>
    <td align="center" colspan="2"><img src="art/poses/duo_rocket.png" alt="Two crabs building a Saturn V style rocket" width="204"><br>Duo: big rocket</td>
    <td align="center" colspan="2"><img src="art/poses/duo_bomb.png" alt="Two crabs and a big leaking bomb: this is fine" width="252"><br>Duo: this is fine</td>
  </tr>
  <tr>
    <td align="center" colspan="4"><img src="art/poses/duo_boom.png" alt="The bomb explodes: a comic BOOM" width="252"><br>Duo: this was not fine</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/duo_rps.png" alt="Two crabs play rock paper scissors" width="168"><br>Duo: rock paper scissors</td>
    <td align="center"><img src="art/poses/duo_selfie.png" alt="Two crabs take a selfie" width="168"><br>Duo: selfie</td>
    <td align="center"><img src="art/poses/duo_pair.png" alt="Pair programming: a bug shows up" width="168"><br>Duo: pair programming</td>
    <td align="center"><img src="art/poses/duo_pillow.png" alt="Two crabs in a pillow fight" width="168"><br>Duo: pillow fight</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/duo_leapfrog.png" alt="A crab leaps over the other" width="168"><br>Duo: leapfrog</td>
    <td align="center"><img src="art/poses/duo_mirror.png" alt="Two crabs play mirror" width="168"><br>Duo: mirror</td>
    <td align="center"><img src="art/poses/duo_chess.png" alt="Two crabs play chess" width="168"><br>Duo: chess</td>
    <td align="center"><img src="art/poses/trio_conga.png" alt="Three crabs in a conga line" width="168"><br>Trio: conga</td>
  </tr>
  <tr>
    <td align="center" colspan="2"><img src="art/poses/duo_tug.png" alt="Two crabs in a tug of war" width="228"><br>Duo: tug of war</td>
    <td align="center" colspan="2"><img src="art/poses/duo_pong.png" alt="Two crabs play ping pong" width="228"><br>Duo: ping pong</td>
  </tr>
  <tr>
    <td align="center" colspan="2"><img src="art/poses/duo_picnic.png" alt="Two crabs have a picnic, an ant steals a crumb" width="240"><br>Duo: picnic</td>
    <td align="center" colspan="2"><img src="art/poses/duo_seesaw.png" alt="Two crabs on a seesaw" width="228"><br>Duo: seesaw</td>
  </tr>
  <tr>
    <td align="center" colspan="4"><img src="art/poses/duo_deploy.png" alt="A crab presses the DEPLOY button on a Friday" width="192"><br>Duo: deploy on Friday</td>
  </tr>
  <tr>
    <td align="center"><img src="art/poses/trio_pyramid.png" alt="Three crabs make a pyramid" width="168"><br>Trio: pyramid</td>
    <td align="center"><img src="art/poses/trio_band.png" alt="Three crabs play in a band" width="204"><br>Trio: band</td>
    <td align="center"><img src="art/poses/trio_standup.png" alt="Three crabs in a stand-up meeting" width="204"><br>Trio: stand-up</td>
    <td align="center"><img src="art/poses/trio_review.png" alt="Three crabs in a code review: LGTM" width="192"><br>Trio: code review</td>
  </tr>
  <tr>
    <td align="center" colspan="4"><img src="art/poses/trio_ritual.png" alt="Three cultist crabs summon a demon" width="228"><br>Trio: Saint Algo ritual</td>
  </tr>
</table>

The pictures are drawn by the same code as the app (`src/Canvas.cpp`). To draw them again:
`cmake --build build --target render_poses`, then `build\render_poses.exe art\poses`
(after `build.cmd`, in a shell where the MSVC tools are set up). For the animated GIF:
`build\render_poses.exe --clips frames.bin`, then
`python tools\make_gif.py frames.bin art\strayclawd.gif` (Python 3, no extra package).
