# Comparison with the JPEG family

BD-rate of our codec relative to each reference (negative = we need fewer bits).

Reference: results/rd/jpeg.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (19) | -46.64 | +4.064 |
| results/rd/v5_final.csv | ppm (12) | -53.84 | +4.482 |
| results/rd/v5_final.csv | pgm (7) | -34.31 | +3.348 |

Reference: results/rd/jpeg444.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (19) | -35.20 | +3.095 |
| results/rd/v5_final.csv | ppm (12) | -35.72 | +2.947 |
| results/rd/v5_final.csv | pgm (7) | -34.31 | +3.348 |

Reference: results/rd/jpeg2000.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (19) | -0.12 | +0.028 |
| results/rd/v5_final.csv | ppm (12) | +2.46 | -0.111 |
| results/rd/v5_final.csv | pgm (7) | -4.55 | +0.268 |

Reference: results/rd/jpegxl.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (19) | -18.81 | +1.410 |
| results/rd/v5_final.csv | ppm (12) | -26.46 | +1.878 |
| results/rd/v5_final.csv | pgm (7) | -5.70 | +0.608 |

## By PSNR range, relative to JPEG 2000

Reference: results/rd/jpeg2000.csv   (PSNR range 25-32 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (19) | +8.19 | -0.287 |
| results/rd/v5_final.csv | ppm (12) | +8.77 | -0.313 |
| results/rd/v5_final.csv | pgm (7) | +7.20 | -0.241 |

Reference: results/rd/jpeg2000.csv   (PSNR range 32-40 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (19) | +0.86 | +0.099 |
| results/rd/v5_final.csv | ppm (12) | +2.09 | -0.039 |
| results/rd/v5_final.csv | pgm (7) | -1.24 | +0.337 |

Reference: results/rd/jpeg2000.csv   (PSNR range 40-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v5_final.csv | all (18) | -5.01 | +1.110 |
| results/rd/v5_final.csv | ppm (11) | -0.22 | +0.149 |
| results/rd/v5_final.csv | pgm (7) | -12.54 | +2.620 |

## Time and memory

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| v5_final | 228 | 24.5 | 26.8 | 6.0 | 6.0 | 11.2 / 10.6 |
| jpeg | 228 | 4.6 | 3.5 | 3.2 | 2.2 | 6.8 / 2.2 |
| jpeg444 | 228 | 6.0 | 4.2 | 3.7 | 2.2 | 6.8 / 2.2 |
| jpeg2000 | 228 | 84.1 | 22.4 | 11.0 | 8.7 | 22.3 / 16.3 |
| jpegxl | 228 | 122.7 | 24.6 | 39.3 | 17.5 | 136.6 / 49.6 |
