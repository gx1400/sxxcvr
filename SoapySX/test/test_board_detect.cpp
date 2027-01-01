// SPDX-License-Identifier: MIT
//
// Unit tests for board_detect.hpp. No hardware, no SoapySDR:
//   cmake -S SoapySX -B build && cmake --build build && ctest --test-dir build

#include "../board_detect.hpp"

#include <cstdio>
#include <cstdlib>

using namespace soapysx;

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); failures++; } \
} while (0)

static HatId hat(const char *vendor, const char *product, unsigned id, unsigned ver)
{
    HatId h;
    h.present = true;
    h.vendor = vendor;
    h.product = product;
    h.product_id = id;
    h.product_ver = ver;
    return h;
}

static const HatId NO_HAT{};
static const HatId SXCEIVER = hat("OH2EAT", "SXceiver", 0x1255, 0x0101);
static const HatId M17_REV_B = hat("M17 Foundation", "SX1255 HAT rev B", 0x1255, 0x0002);
static const HatId M17_REV_A = hat("M17 Foundation", "SX1255 HAT rev A", 0x1255, 0x0001);
static const HatId M17_NEW_ID = hat("M17 Foundation", "SX1255 HAT rev C", 0x4D17, 0x0003);
static const HatId OLD_SXCEIVER_NO_VENDOR = hat("", "", 0x1255, 0x0100);

static void test_choose_board()
{
    // board=auto
    CHECK(choose_board("auto", NO_HAT, false) == "sxceiver");   // historical default
    CHECK(choose_board("auto", NO_HAT, true) == "m17");         // sx1255_m17_raspberrypi marker
    CHECK(choose_board("auto", SXCEIVER, false) == "sxceiver");
    CHECK(choose_board("auto", M17_REV_B, false) == "m17");     // EEPROM board, upstream overlay
    CHECK(choose_board("auto", M17_REV_A, false) == "m17");     // rev A with a retrofitted EEPROM
    CHECK(choose_board("auto", M17_NEW_ID, false) == "m17");    // proposed product ID
    CHECK(choose_board("auto", OLD_SXCEIVER_NO_VENDOR, false) == "sxceiver");
    // An explicit board always wins.
    CHECK(choose_board("sxceiver", M17_REV_B, true) == "sxceiver");
    CHECK(choose_board("m17", SXCEIVER, false) == "m17");
    CHECK(choose_board("m17-hat", NO_HAT, false) == "m17-hat");
}

static void test_identification()
{
    CHECK(hat_is_m17(M17_REV_A) && !hat_is_sxceiver(M17_REV_A));
    CHECK(hat_is_m17(M17_NEW_ID));
    CHECK(hat_is_sxceiver(SXCEIVER) && !hat_is_m17(SXCEIVER));
    CHECK(hat_is_sxceiver(OLD_SXCEIVER_NO_VENDOR));
    CHECK(!hat_is_m17(NO_HAT) && !hat_is_sxceiver(NO_HAT));
    // Same product ID, different vendor: not an SXceiver.
    CHECK(!hat_is_sxceiver(hat("Someone Else", "X", 0x1255, 1)));
    CHECK(board_is_m17("m17") && board_is_m17("m17-hat") && !board_is_m17("sxceiver"));
}

static void test_mismatch_warning()
{
    CHECK(board_mismatch_warning("m17", M17_REV_B).empty());
    CHECK(board_mismatch_warning("sxceiver", SXCEIVER).empty());
    CHECK(board_mismatch_warning("sxceiver", NO_HAT).empty());
    CHECK(board_mismatch_warning("m17", NO_HAT).empty());
    CHECK(!board_mismatch_warning("sxceiver", M17_REV_A).empty());
    CHECK(!board_mismatch_warning("m17", SXCEIVER).empty());
}

static void test_pick_pcm_devices()
{
    // sx1255-hat from the EEPROM: capture 0, playback 1
    auto p = pick_pcm_devices({{0, true, false}, {1, false, true}});
    CHECK(p && p->first == 0 && p->second == 1);
    // sx1255_m17_raspberrypi / SXceiver overlay: capture 1, playback 0
    p = pick_pcm_devices({{0, false, true}, {1, true, false}});
    CHECK(p && p->first == 1 && p->second == 0);
    // A full-duplex device serves both when nothing better exists.
    p = pick_pcm_devices({{0, true, true}});
    CHECK(p && p->first == 0 && p->second == 0);
    // Single-direction devices are preferred over a duplex one.
    p = pick_pcm_devices({{0, true, true}, {2, true, false}, {3, false, true}});
    CHECK(p && p->first == 2 && p->second == 3);
    // Missing a direction, or no devices: no answer, use the profile defaults.
    CHECK(!pick_pcm_devices({{0, true, false}}));
    CHECK(!pick_pcm_devices({}));
}

static void test_parsers()
{
    CHECK(dt_string(std::string("M17 Foundation\0", 15)) == "M17 Foundation");
    CHECK(dt_string("m17\n") == "m17");
    CHECK(dt_string("") == "");
}

int main()
{
    test_choose_board();
    test_identification();
    test_mismatch_warning();
    test_pick_pcm_devices();
    test_parsers();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("board_detect: all checks passed\n");
    return EXIT_SUCCESS;
}
