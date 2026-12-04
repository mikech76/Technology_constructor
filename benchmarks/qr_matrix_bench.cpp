// QR layer row for the 10-file matrix. Separate TU because the QR header
// defines its own ZVD_Monolith334/CubeLevel2Anchor and cannot be included
// together with the master suite in one translation unit.

#define main zvd_qr_cli_unused_main
#define ZVD_VISUAL_CRYPTO_MAIN 1
#include "13.11_ZVD_QR_Messenger_v34.hpp"
#undef main

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
using Clock = std::chrono::steady_clock;
double ms_since(const Clock::time_point& t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}
double pctl(std::vector<double> v, double q) {
    if (v.empty()) return 0.0;
    std::sort(v.begin(), v.end());
    const double k = (v.size() - 1) * q;
    const size_t f = static_cast<size_t>(std::floor(k));
    const size_t c = static_cast<size_t>(std::ceil(k));
    if (f == c) return v[f];
    return v[f] * (c - k) + v[c] * (k - f);
}
template <typename F> double median_ms(F&& fn, int n = 3) {
    std::vector<double> t;
    for (int i = 0; i < n; ++i) {
        const auto t0 = Clock::now();
        fn();
        t.push_back(ms_since(t0));
    }
    return pctl(t, 0.5);
}
std::string fmt(double v, int nd = 2) {
    char b[64];
    std::snprintf(b, sizeof(b), "%.*f", nd, v);
    return b;
}
} // namespace

int main() {
    const std::string msg(128, 'Q');
    const ZvdVisualKey key{"ZVD2026VarnaCore", 137u};
    std::vector<uint8_t> bmp(ZVD_MAX_VISUAL_FRAME_BYTES);
    std::vector<uint8_t> gray(ZVD_MAX_VISUAL_FRAME_BYTES);
    std::vector<uint8_t> photo(ZVD_MAX_VISUAL_FRAME_BYTES);
    std::vector<uint8_t> rx(16384);
    size_t bmp_len = 0, photo_len = 0, rx_len = 0;
    uint64_t seq = 0;
    uint32_t w = 0, h = 0;

    const double enc_ms = median_ms([&] {
        (void)zvd_qr_encode_frame_image(
            reinterpret_cast<const uint8_t*>(msg.data()), msg.size(), key, 101,
            true, ZvdQrImageFormat::BMP_24, bmp.data(), bmp.size(), &bmp_len);
    });
    const double dec_ms = median_ms([&] {
        (void)zvd_tri_decode_from_photo(bmp.data(), bmp_len, key,
                                        rx.data(), rx.size(), &rx_len, &seq);
    });
    const bool clean = rx_len == msg.size() &&
                       std::memcmp(rx.data(), msg.data(), msg.size()) == 0;

    bool pg = ZvdQrVisualDetail::parse_image_to_gray(
        bmp.data(), bmp_len, gray.data(), gray.size(), w, h);
    if (pg) {
        ZvdQrCliDetail::simulate_photo_contrast_and_noise(gray.data(), w, h, 0x13112026ULL);
        photo_len = ZvdQrVisualDetail::encode_bmp_24bit_mono_buffer(
            gray.data(), w, h, photo.data(), photo.size());
        rx_len = 0;
        (void)zvd_tri_decode_from_photo(photo.data(), photo_len, key,
                                        rx.data(), rx.size(), &rx_len, &seq);
    }
    const bool noisy = pg && rx_len == msg.size() &&
                       std::memcmp(rx.data(), msg.data(), msg.size()) == 0;

    std::printf("| standalone | `13.11_ZVD_QR_Messenger_v34.hpp` | 128 B visual frame | raw 128 B | %zu B | %.1fx | %.2f ms enc / %.2f ms dec | clean %s, noisy %s |\n",
                bmp_len, static_cast<double>(bmp_len) / msg.size(), enc_ms, dec_ms,
                clean ? "YES" : "NO", noisy ? "YES" : "NO");
    return 0;
}
