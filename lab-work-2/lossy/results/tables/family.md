# Comparison with the JPEG family

BD-rate of our codec relative to each reference (negative = we need fewer bits).

Reference: results/rd/jpeg.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (19) | -25.37 | +2.239 |
| results/rd/v3.csv | ppm (12) | -33.43 | +2.900 |
| results/rd/v3.csv | pgm (7) | -11.54 | +1.104 |

Reference: results/rd/jpeg444.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (19) | -14.96 | +1.265 |
| results/rd/v3.csv | ppm (12) | -16.95 | +1.359 |
| results/rd/v3.csv | pgm (7) | -11.54 | +1.104 |

Reference: results/rd/jpeg2000.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (19) | +32.03 | -1.707 |
| results/rd/v3.csv | ppm (12) | +33.56 | -1.676 |
| results/rd/v3.csv | pgm (7) | +29.39 | -1.761 |

Reference: results/rd/jpegxl.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (19) | +6.54 | -0.427 |
| results/rd/v3.csv | ppm (12) | -3.19 | +0.308 |
| results/rd/v3.csv | pgm (7) | +23.22 | -1.686 |

## By PSNR range, relative to JPEG 2000

Reference: results/rd/jpeg2000.csv   (PSNR range 25-32 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (19) | +65.56 | -2.252 |
| results/rd/v3.csv | ppm (12) | +62.27 | -2.152 |
| results/rd/v3.csv | pgm (7) | +71.20 | -2.423 |

Reference: results/rd/jpeg2000.csv   (PSNR range 32-40 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (19) | +31.71 | -1.562 |
| results/rd/v3.csv | ppm (12) | +31.84 | -1.546 |
| results/rd/v3.csv | pgm (7) | +31.47 | -1.591 |

Reference: results/rd/jpeg2000.csv   (PSNR range 40-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v3.csv | all (18) | +14.76 | -1.132 |
| results/rd/v3.csv | ppm (11) | +18.59 | -1.621 |
| results/rd/v3.csv | pgm (7) | +8.75 | -0.363 |

## Time and memory

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| v3 | 228 | 17.8 | 20.4 | 6.0 | 5.9 | 11.1 / 10.5 |
| jpeg | 228 | 4.6 | 3.5 | 3.2 | 2.2 | 6.8 / 2.2 |
| jpeg444 | 228 | 6.0 | 4.2 | 3.7 | 2.2 | 6.8 / 2.2 |
| jpeg2000 | 228 | 84.1 | 22.4 | 11.0 | 8.7 | 22.3 / 16.3 |
| jpegxl | 228 | 122.7 | 24.6 | 39.3 | 17.5 | 136.6 / 49.6 |
