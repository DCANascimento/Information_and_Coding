# Comparison with the JPEG family

BD-rate of our codec relative to each reference (negative = we need fewer bits).

Reference: results/rd/jpeg.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (19) | -43.69 | +3.916 |
| results/rd/v4.csv | ppm (12) | -50.27 | +4.328 |
| results/rd/v4.csv | pgm (7) | -32.40 | +3.209 |

Reference: results/rd/jpeg444.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (19) | -33.20 | +2.960 |
| results/rd/v4.csv | ppm (12) | -33.66 | +2.815 |
| results/rd/v4.csv | pgm (7) | -32.40 | +3.209 |

Reference: results/rd/jpeg2000.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (19) | +3.11 | -0.165 |
| results/rd/v4.csv | ppm (12) | +5.82 | -0.299 |
| results/rd/v4.csv | pgm (7) | -1.54 | +0.065 |

Reference: results/rd/jpegxl.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (19) | -16.59 | +1.268 |
| results/rd/v4.csv | ppm (12) | -23.79 | +1.721 |
| results/rd/v4.csv | pgm (7) | -4.25 | +0.490 |

## By PSNR range, relative to JPEG 2000

Reference: results/rd/jpeg2000.csv   (PSNR range 25-32 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (19) | +19.78 | -0.706 |
| results/rd/v4.csv | ppm (12) | +20.25 | -0.733 |
| results/rd/v4.csv | pgm (7) | +18.97 | -0.658 |

Reference: results/rd/jpeg2000.csv   (PSNR range 32-40 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (19) | +3.06 | -0.011 |
| results/rd/v4.csv | ppm (12) | +4.10 | -0.140 |
| results/rd/v4.csv | pgm (7) | +1.29 | +0.210 |

Reference: results/rd/jpeg2000.csv   (PSNR range 40-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v4.csv | all (18) | -5.03 | +1.132 |
| results/rd/v4.csv | ppm (11) | -0.23 | +0.149 |
| results/rd/v4.csv | pgm (7) | -12.58 | +2.676 |

## Time and memory

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| v4 | 228 | 24.6 | 24.4 | 6.0 | 5.9 | 11.0 / 10.4 |
| jpeg | 228 | 4.6 | 3.5 | 3.2 | 2.2 | 6.8 / 2.2 |
| jpeg444 | 228 | 6.0 | 4.2 | 3.7 | 2.2 | 6.8 / 2.2 |
| jpeg2000 | 228 | 84.1 | 22.4 | 11.0 | 8.7 | 22.3 / 16.3 |
| jpegxl | 228 | 122.7 | 24.6 | 39.3 | 17.5 | 136.6 / 49.6 |
