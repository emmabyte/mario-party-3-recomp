# Netplay

Online play is input lockstep: each player runs the game on their own computer, only the controllers' inputs travel,
and every copy of the game reads the same four controllers on the same frame. The code is `lib/mario-party-engine`'s
`src/netplay`, the same in each Mario Party recomp: `core/` runs the sessions and knows no game, `hudson.cpp` is the
engine's side (the pad ring, the clocks, the sound thread, the heaps and processes), and its headers say how it works
(`netplay.h`, `hudson.cpp`, `core/session.cpp`; `core/netplay_core.cpp` lists the environment variables). The
launcher's **Online Play** hosts or joins a party; the settings' Online tab keeps the name, the port and the address
last joined.

This game's part is where it keeps what netplay reads and writes, and the hooks that reach it:

- `src/netplay/mario_party_3.cpp`: the game's `GameSpec`, by the decomp's symbols. Its header and comments name each
  address.
- `us.toml`'s netplay section: the hooks in the game's functions, each beside the function it hooks. They are the pad
  ring's fill and drain, the VI handler's count and its sound clients, the main loop's and the swap chain's waits, the
  SI manager's wait, the copies of `frandom` in five overlays (the minigames', msetup, opening, staff, storyresult), the sound driver's thread, its tune's bank and its sizing
  of samples.
- `patches/background.c`'s and `patches/duel_background.c`'s `tile_slot`, which replaces the game's send of a
  background piece to its loader: it calls `mp_netplay_loader_wait` (in `patches/syms.ld`) so that a session waits for each piece.
- `mp_play_aspect_ratio` (`src/game/recomp_api.cpp`, `patches/syms.ld`): what `patches/background.c`,
  `patches/duel_background.c` and `patches/widescreen.c` work game state out from (a board's camera), and
  `mp_play_picture_widening` beside it, which `us.toml`'s hooks stretch a reach the game keeps by (Cheep Cheep Chase's
  course, Tidal Toss's wall, a board's models, Story Mode's Lakitus). During a session, a recording or a replay they
  are 16:9's whatever the window, so copies with windows of different shapes play the same game. Drawing still follows
  the window.
- `src/main/main.cpp`: the handshake at the game's entry, Online Play in the launcher and its return there when a party
  ends, and the sound's cushion during a session.
- `CMakeLists.txt` builds it with the engine's `netplay.cmake`. `MP_NETPLAY` (on by default) off leaves it out, and the
  hooks answer as they do when no session runs.

## What is this game's

- The hash leaves out what the runtime and the game's system threads write as real time passes (`excluded`): the
  threads and their stacks, the swap chain's and the scheduler's queues and messages, the performance meter (HuProf),
  the Rumble Paks' state, the framebuffers' order, the audio heap, and where the frame's display list has got to, which
  a wider window moves. Each was found by diffing RDRAM between a recording and its replay
  (`tools/netplay_rdram_diff.py`). The swap chain's stack grows down from its array's end, since the game hands
  `osCreateThread` the array's start, so the array below that is left out too.
- The audio heap is left out of the hash but taken from the save. The sound driver's thread writes it from where its
  own registers have it in its buffers, which differs in a copy that joins a party again from its boot.
- The sound driver picks between two sizes at each retrace, 552 samples or 368, by how much sound is queued and which
  it made last. During a session netplay answers its question of how much is queued so that it makes the smaller size
  7 retraces in 69 (`ai_length`), 533 1/3 samples on average, as 32 kHz plays in 60 retraces a second.
- The EEPROM is 16 Kbit, 2 KB, which the host's hello carries compressed.
- A board's background loader is two threads (0x65 reads a piece from the ROM, 0x64 decompresses it) in either of two
  overlays, .shared_board's and .name_81's, at the same addresses. The hash leaves out their OSThreads and stacks. A
  take-up ends them and starts them again where the save has them waiting, those of the overlay that is loaded.
- The strings' ROM address and count follow the heaps' pointers (`D_800B1A40_main`), and look to a take-up like a
  thread's fields, but for a priority and an id of 0: a take-up knows a thread by those not both being 0.

## Tests

On Linux, with the program built (README) and Xvfb, xdotool and a Vulkan driver:

```sh
tools/netplay_replay_test.sh build <ROM> out/netplay 5400   # a recording and two replays, every frame's hash compared
tools/netplay_session_test.sh build <ROM> out/session 5400  # two copies in a session over UDP on localhost
```

Their headers list the variables. `NETPLAY_TEST_GUEST_WINDOW=1280x540` gives the guest a wider window,
`NETPLAY_TEST_GUEST_ENV="MP_NETPLAY_TEST_POKE=3000:800D1110"` changes a byte of a player's data on the guest at frame
3000 (a desync, which the session resyncs from the host's last party save), and `NETPLAY_TEST_REJOIN=10` with
`NETPLAY_TEST_GUEST_ENV="MP_NETPLAY_TEST_LEAVE=3000:2"` has player 2 leave and join again.
