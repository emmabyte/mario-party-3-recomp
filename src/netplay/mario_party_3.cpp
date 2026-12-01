// Netplay's Mario Party 3 side: where the game keeps what lib/mario-party-engine's netplay reads and writes (its
// GameSpec, src/netplay/netplay.h there), which src/main/main.cpp starts it with. The hooks the engine's netplay needs
// in the game are us.toml's (the netplay section there lists them). Everything here is by the decomp's symbols (syms/,
// lib/marioparty3), and mostly where Mario Party 1 keeps the same (its src/netplay/mario_party.cpp), the engine being
// the same code.
//
// The environment: the engine's src/netplay/core/netplay_core.cpp lists netplay's variables.

#include "../../lib/mario-party-engine/src/netplay/netplay.h"

#include <string>

#ifndef MP_BUILD_COMMIT
#define MP_BUILD_COMMIT ""
#endif

namespace {
    // The two overlays a board's background loader is in (syms/'s .shared_board and .name_81, by their ROM).
    constexpr uint32_t SHARED_BOARD_ROM = 0x000EA790;
    constexpr uint32_t OVERLAY_81_ROM = 0x000BE940;

    // The sound queued that netplay answers the driver with, by its count of retraces: 7 retraces of every 69 more
    // than the threshold (the smaller size) and the rest nothing (the larger), 36800 samples in all, 533 1/3 a retrace
    // on average, as 32 kHz plays in 60 retraces a second.
    uint32_t ai_length(uint32_t retraces) {
        return (retraces * 7) % 69 >= 62 ? 0x4000 : 0;
    }

    mp_netplay::GameSpec spec() {
        mp_netplay::GameSpec s;
        s.game_id = "marioparty3";
        s.save_file_name = "marioparty3.n64.us.1.0.bin";
        s.rom_hash = 0x39f865d6ec68e629ULL; // src/main/main.cpp's supported_games
        s.save_size = 0x800;                // 16 Kbit of EEPROM

        // The pad ring: _ReadController fills it at each VI, FlushController drains it once a frame.
        s.ring = 0x800ABE40;       // 8 entries of 4 OSContPads
        s.ring_count = 0x800ABF80; // entries waiting
        s.ring_read = 0x800ABF82;  // the last entry read; the next to write after it
        s.vi_count = 0x800D2094;     // the VIs since boot (EventHandler's count)
        s.frames_drawn = 0x800D1F70; // the frames drawn since boot

        // What the hash leaves out: RDRAM the runtime and the game's system threads write as real time passes, which
        // two runs of the same inputs never share and the game's logic never reads back. Found by diffing RDRAM
        // between a recording and its replay (Mario Party 1's tools/netplay_rdram_diff.py) and named by the decomp's
        // symbols.
        s.excluded = {
            { 0x800A12A0, 0x800A12A4 }, // the main loop's count of frames queued to draw
            { 0x800A8AF0, 0x800A9650 }, // gThread1Stack, gInitThread, gMainThread: OSThreads hold the runtime's pointers
            { 0x800A97C0, 0x800ABDB8 }, // the sound driver's thread: its stack, OSThread (0x800AB7F0), queues, ring
            // The swap chain's stack, which grows down from 0x800AE000 (the game hands osCreateThread swapChainStack's
            // start, not its end)
            { 0x800ADC00, 0x800AE000 },
            { 0x800AE000, 0x800B1998 }, // swapChainTask, gSwapChainMesgQueue, gMesgQueue and their messages
            { 0x800B23E0, 0x800B29F0 }, // the performance meter's times (osGetTime), queue and display list (HuProf)
            { 0x800BBAC0, 0x800BD7B0 }, // the VI's clients and queue, three threads with their stacks, the
                                        // scheduler's queues, the SI manager's thread and stack
            { 0x800BDA00, 0x800BDA30 }, // the Rumble Paks' state, which the SI manager's thread counts down at each VI
                                        // and only the motors read
            { 0x800C39A8, 0x800C4BC0 }, // the VI manager's thread, its queue and messages
            { 0x800CB89C, 0x800CB8A0 }, // currFrameBuffer
            { 0x800CC0A4, 0x800CC0A8 }, // frames the swap chain has shown
            { 0x800CC390, 0x800CC3D8 }, // the swap chain's task data and queues
            { 0x800CC4E8, 0x800CC698 }, // swapChainThread
            { 0x800CCF38, 0x800CCF50 }, // a message queue
            { 0x800CE2F4, 0x800D0300 }, // a thread's stack
            { 0x800D1220, 0x800D1238 }, // the SI manager's queue
            { 0x800D1F70, 0x800D1F74 }, // a count of frames shown
            // D_800D1FF4: where the frame's display list has got to, which reaches further in a window wider than 4:3
            // (lib/mario-party-engine's camera_view.c adds RT64's commands there) and is only drawn
            { 0x800D1FF4, 0x800D1FF8 },
            { 0x800D2090, 0x800D2098 }, // nextFrameBuffer, the VI count
            // The audio heap (0x80000 bytes, which the game hands the sound driver as it starts), which the sound
            // driver's thread writes as it makes the sound, by where in its buffers its own registers have it. A copy
            // that takes a save up from its boot (joining a party again) has its thread elsewhere in them; a take-up
            // takes the heap from the save all the same (audio_heap, below).
            { 0x802E0000, 0x80360000 },
            // A board's background loader's threads (below), in .name_81 and in .shared_board: their OSThreads, which
            // hold the runtime's own pointers while the overlay is loaded, and their stacks, where the one that has
            // handed its piece on may still be going (and 5 KB of another overlay's otherwise)
            { 0x801032F0, 0x80104880 },
        };
        // Left out of the hash but not kept through a resync: ringBufferIndex, where the graphics' messages have got to
        // in gMesgRingBuffer (0x40 of 0x14 bytes). Two copies' differ once they have gone back to a save, by what
        // each had in flight.
        s.unhashed = {
            { 0x800CB8AC, 0x800CB8B0 },
            { 0x800CBB80, 0x800CC080 },
        };
        s.audio_heap = 0x802E0000;        // the audio heap, above
        s.sound_thread_area = 0x800A97C0; // the sound driver's thread's stack, OSThread and queues
        s.sound_thread = 0x800AB7F0;      // its OSThread, which stays this copy's

        // The game's heaps: perm_heap_addr's and temp_heap_addr's.
        s.heaps = { 0x800B1A10, 0x800B1A20 };
        s.process_top = 0x800BBA8C; // HuPrcCall's list of processes
        // The three processes the game keeps for good, each a loop that sleeps a frame at a time.
        s.kept_processes = { 0x8000E740, 0x8000E78C, 0x8000E7B8 };

        // The display lists the logic writes each frame: their count, the commands in each, and their addresses.
        s.dl_count = 0x800D1FF0;
        s.dl_size = 0x800D5306;
        s.dl_list = 0x800D1F38;

        // gSwapChainMesgTotal: the frames handed to the swap chain and not yet drawn, which a take-up waits to come to 0.
        s.gfx_in_flight = 0x800CC3BC;
        s.overlay_now = 0x800CE200; // omovl: the overlay the overlay manager last went to
        // GwPlayer: 0x38 bytes each, the port at +2, the flags a byte at +4 (bit 0: a computer)
        s.players = 0x800D1108;
        s.player_size = 0x38;
        s.player_port = 2;
        s.player_flags = 4;
        s.player_flags_bytes = 1;
        s.player_cpu_bit = 0;

        // The sound driver's thread (func_80008750_main), its retraces from the VI handler (EventBroadcast's clients)
        // on its queue; the scheduler's queue of sound tasks (ScExecuteAudio's); and the driver's count of retraces.
        s.audio_queue = 0x800AB9A0;
        s.client_list = 0x800BBAC0;
        s.task_queue = 0x800CC3A0;
        s.task_slot = 0x3C;
        s.audio_retraces = 0x800ABA78;
        // func_8000889C_main makes the larger of its two sizes (D_800ABA96, 552 samples) unless more sound is queued
        // than its threshold (D_800ABA98 + 0xB8 samples) and it made the larger the last time, when it makes the
        // smaller (D_800ABA8E, 368): ai_length's answers.
        s.ai_length_for = ai_length;

        // A board's background loader, in two overlays: the board sends a piece to thread 0x65, which reads it from
        // the ROM, and 0x64 decompresses it, at the priority the board gives it (us.toml's hooks wait for each piece).
        s.threads = {
            { 0x80103EC0, 0x64, 0x800E6DEC, 0x80104880, 0x80104880, 1, 0x80104070, SHARED_BOARD_ROM },
            { 0x80103510, 0x65, 0x800E6C80, 0x80103EC0, 0x80103468, 4, 0, SHARED_BOARD_ROM },
            { 0x80103CA0, 0x64, 0x800E5784, 0x80104660, 0x80104660, 1, 0x80103E50, OVERLAY_81_ROM },
            { 0x801032F0, 0x65, 0x800E5618, 0x80103CA0, 0x80103210, 4, 0, OVERLAY_81_ROM },
        };
        return s;
    }
}

// src/main/main.cpp, as the program starts.
void mario_party_3_netplay_init(const ultramodern::input::callbacks_t& callbacks, const std::string& version) {
    mp_netplay::init(spec(), callbacks, version, MP_BUILD_COMMIT);
}
