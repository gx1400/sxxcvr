// SPDX-License-Identifier: MIT
//
// Board and ALSA device selection for SoapySX, kept free of hardware access
// and SoapySDR so it can be unit tested (test/test_board_detect.cpp).

#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace soapysx {

// Vendor strings in the HAT ID EEPROMs (Raspberry Pi HAT format, vendor info
// atom). The HAT specification has no product ID registry, so a product ID
// only identifies a board together with its vendor: the SXceiver and the M17
// Project SX1255 HAT both use product_id 0x1255.
constexpr const char *SXCEIVER_VENDOR = "OH2EAT";
constexpr const char *M17_VENDOR = "M17 Foundation";
constexpr unsigned SX1255_PRODUCT_ID = 0x1255;
// Proposed product ID for M17 Foundation HATs
// (M17-Project/SX1255_HAT-hw#4); accepted alongside 0x1255.
constexpr unsigned M17_PRODUCT_ID = 0x4D17;

// Contents of /proc/device-tree/hat, as far as it could be read.
struct HatId {
    bool present = false;        // the hat node exists
    std::string vendor;          // "" if unreadable
    std::string product;
    unsigned product_id = 0;     // 0 if unreadable
    unsigned product_ver = 0;
};

// True when the EEPROM identifies an M17 Foundation board.
inline bool hat_is_m17(const HatId &hat)
{
    return hat.present && (hat.vendor == M17_VENDOR || hat.product_id == M17_PRODUCT_ID);
}

// True when the EEPROM identifies an SXceiver. An EEPROM without a vendor
// string but with the shared ID is taken as an SXceiver, as before.
inline bool hat_is_sxceiver(const HatId &hat)
{
    return hat.present && !hat_is_m17(hat)
        && (hat.vendor == SXCEIVER_VENDOR
            || (hat.vendor.empty() && hat.product_id == SX1255_PRODUCT_ID));
}

// Resolve board=auto. An explicit board is returned unchanged.
//   1. The M17 overlay marker node (sx1255_m17_raspberrypi) selects m17.
//   2. An M17 Foundation HAT EEPROM (rev B, or rev A with an EEPROM, which
//      loads the upstream sx1255-hat overlay) selects m17.
//   3. Anything else selects sxceiver, the historical default.
inline std::string choose_board(const std::string &requested, const HatId &hat, bool m17_marker)
{
    if (requested != "auto")
        return requested;
    if (m17_marker || hat_is_m17(hat))
        return "m17";
    return "sxceiver";
}

inline bool board_is_m17(const std::string &board)
{
    return board == "m17" || board == "m17-hat";
}

// A warning to log when the chosen profile contradicts the EEPROM, or "".
inline std::string board_mismatch_warning(const std::string &board, const HatId &hat)
{
    if (!hat.present)
        return "";
    if (board_is_m17(board) && hat_is_sxceiver(hat))
        return "board=" + board + " was requested, but the HAT EEPROM identifies an SXceiver (vendor \""
            + hat.vendor + "\")";
    if (!board_is_m17(board) && hat_is_m17(hat))
        return "board=" + board + " was requested, but the HAT EEPROM identifies an M17 Foundation board (\""
            + hat.product + "\"); the SXceiver profile drives GPIOs that are inputs on that board";
    return "";
}

// One PCM device of an ALSA card and the directions it supports.
struct PcmDevice {
    int device;
    bool capture;
    bool playback;
};

// Pick the capture (RX) and playback (TX) devices by direction. The SX1255
// overlays create one capture-only and one playback-only device, but their
// numbering depends on the overlay (and on how the overlay was applied), so
// fixed numbers are fragile. Returns nothing unless both are found.
inline std::optional<std::pair<int, int>> pick_pcm_devices(const std::vector<PcmDevice> &devices)
{
    // Prefer a single-direction device; fall back to the first device that
    // supports the direction (a full-duplex PCM can then serve both).
    auto pick = [&devices](bool want_capture) -> std::optional<int> {
        std::optional<int> any;
        for (const auto &d : devices) {
            const bool has = want_capture ? d.capture : d.playback;
            const bool other = want_capture ? d.playback : d.capture;
            if (has && !other)
                return d.device;
            if (has && !any)
                any = d.device;
        }
        return any;
    };
    const auto rx = pick(true);
    const auto tx = pick(false);
    if (!rx || !tx)
        return std::nullopt;
    return std::make_pair(*rx, *tx);
}

// A device-tree string property: the text before the first NUL, without a
// trailing newline.
inline std::string dt_string(const std::string &raw)
{
    std::string s = raw.substr(0, raw.find('\0'));
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r'))
        s.pop_back();
    return s;
}

} // namespace soapysx
