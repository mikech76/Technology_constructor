# Матрица по 10 файлам: индустрия vs индустрия + ZVD

Дата: 2026-12-04. Ветка `layer-matrix`, коммит с этим файлом; GitHub run
`47176141778`.

Это не один общий бенчмарк, а матрица по слоям. Baseline — тот же стек без
данного ZVD-этапа. Для слоёв, где нет прямого индустриального аналога
(например, 120D batch), baseline помечен как «raw copy» или «no-op», а не как
продукт.

Источник: [`benchmarks/layer_matrix_bench.cpp`](./benchmarks/layer_matrix_bench.cpp),
[`benchmarks/qr_matrix_bench.cpp`](./benchmarks/qr_matrix_bench.cpp),
workflow [`14_layer_matrix.yml`](./.github/workflows/14_layer_matrix.yml).

## Таблица

| layer | file | operation | baseline | +ZVD | ratio | speed | note |
|---|---|---|---:|---:|---:|---:|---|
| 0 | `13.11_zvd_datacenter_node_v28_lite.c` | batch ingest | 48,652.7 MB/s copy | 580.7 MB/s | 12.26x fold | 7.1 ns/pkt | baseline is raw copy; not a product |
| 0 | `13.11_zvd_nested_storage_codec_v32.hpp` | 1 MiB pack | 244.4 MB/s, 3.50x | 113.1 MB/s, 3.58x | 3.58x | 9.27 ms | ZVD decode 6.74 ms; bit-perfect YES |
| 0 | `13.11_zvd_nested_storage_codec_v32.hpp` | 1 MiB unpack | 986.6 MB/s | 155.5 MB/s | 3.58x | 6.74 ms | zstd 1.06 ms |
| 1 | `13.11_zvd_local_ai_proxy.cpp` | request hash | 7.0 ns/op | 55.3 ns/op | n/a | 18.1M ops/s | hash only, not full proxy |
| 2 | `13.11_zvd_ddos_aegis_v30.hpp` | 1000 ingress decisions | no-op | 0.5 ns/req | n/a | 1.99M dec/s | blocked 300/300, false pos 700 |
| 2 | `13.11_zvd_cognitive_theatre.hpp` | 1000 cognitive decisions | no arbiter | 1.0 ns/dec | n/a | 999k dec/s | fast 300, deep 700 |
| router | `13.11_zvd_spherical_router_v32.hpp` | 200-cell search p50 | 954 us | 502 us | n/a | 1.90x | exact YES; 118/120 sectors |
| 3 | `13.11_zvd_sovereign_storage_fabric.cpp` | 1 MiB full decode | 3.06 ms | 0.0035 ms p50 | n/a | 881.0x | slot ok 298/1000, bytes 209,792; bit-perfect YES |
| 3 | `13.11_zvd_industry_bridge_v33.hpp` | 1 MiB AEAD | memcpy | 3,645.8 MB/s enc | n/a | 3,706.9 MB/s dec | bit-perfect YES |
| 4 | `13.11_zvd_master_integration_suite_v30.cpp` | ASIL-D POST | no audit | 0.00 ms | n/a | n/a | PASS |
| standalone | `13.11_ZVD_QR_Messenger_v34.hpp` | 128 B visual frame | raw 128 B | 1,459,254 B | 11,400.4x overhead | 0.67 ms enc / 14.31 ms dec | clean NO, noisy NO |

## Что видно

### Codec: +1.1% плотности, но медленнее

ZVD даёт 3.58x против 3.50x на этом тензоре, но:

- pack 113 MB/s против 244 MB/s у zstd;
- unpack 156 MB/s против 987 MB/s.

То есть это не замена zstd. Преимущество ZVD — random access, а не общий
codec.

### Aegis: 300/300 атак, но 700/700 ложных срабатываний

На 1,000 контекстах без VIP/PoW:

- 300 атак заблокированы;
- **700 легитимных запросов тоже заблокированы**.

Модель из `13_synergy` обещала 4 false positives. В реальном
`zvd_aegis_evaluate_ctx` без VIP-токена/PoW они не воспроизводятся. Это
критично для позиционирования: 1.99x нельзя показывать без сценария
аутентификации.

### Router: 1.90x, exact match

200 ячеек, flat vs spherical p50: 954 µs против 502 µs, exact match YES,
118/120 секторов. Это соответствует прежним замерам; размер корпуса влияет
на цифру.

### Storage: 881x, но выборка слотов неполная

Полный decode 1 MiB — 3.06 ms; pread слота — 0.0035 ms p50. Но в матрице
только **298 из 1000** выбранных слотов оказались активными: матрица бьёт
фиксированный `geo_id/slot`, а не читает directory. Это ограничение
harness, не hit rate продукта. Для честного замера нужен directory-aware
выбор слотов.

### AEAD: 3.6 GB/s

ChaCha20-Poly1305 через OpenSSL: 3.65 GB/s encrypt, 3.71 GB/s decrypt,
bit-perfect YES. Это сильная часть.

### QR: 11,400x overhead и decode NO на main

Кадр для 128 B payload — **1,459,254 B**. Это фиксированный overhead
монолита/заголовка/полей, а не сжатие. На `main` decode сейчас NO; PR #6
чинит геометрию и синтетическое фото, но **размер кадра** остаётся отдельной
проблемой для production.

### Master POST: 0.00 ms

ASIL-D POST проходит; на этой шкале время ниже разрешения таймера.

## Что делать дальше

1. **Aegis:** сделать сценарий с VIP/PoW и померить false positives; без
   этого 1.99x — не результат.
2. **Storage:** выбирать активные слоты из directory, а не фиксированный
   `geo_id`.
3. **QR:** уменьшить фиксированный overhead кадра; 1.46 MB на 128 B — не
   продукт.
4. **Codec:** не позиционировать как замену zstd; только random-access
   надстройка.
5. **Повторить матрицу** после PR #6 и после directory-aware storage.

Все цифры — с GitHub runner и зависят от машины. Артефакт workflow —
источник истины.
