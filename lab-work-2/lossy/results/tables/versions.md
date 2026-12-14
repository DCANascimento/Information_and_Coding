# Evolution of the codec

Reference: results/rd/v1.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/v2.csv | all (19) | -11.05 | +1.082 |
| results/rd/v2.csv | ppm (12) | -17.77 | +1.743 |
| results/rd/v2.csv | pgm (7) | +0.48 | -0.050 |
| results/rd/v3.csv | all (19) | -16.95 | +1.584 |
| results/rd/v3.csv | ppm (12) | -23.12 | +2.211 |
| results/rd/v3.csv | pgm (7) | -6.39 | +0.510 |
| results/rd/v4.csv | all (19) | -35.22 | +3.325 |
| results/rd/v4.csv | ppm (12) | -38.66 | +3.722 |
| results/rd/v4.csv | pgm (7) | -29.32 | +2.645 |
| results/rd/v5_final.csv | all (19) | -37.27 | +3.458 |
| results/rd/v5_final.csv | ppm (12) | -40.54 | +3.837 |
| results/rd/v5_final.csv | pgm (7) | -31.66 | +2.809 |

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| v1 | 228 | 15.9 | 17.8 | 6.1 | 5.9 | 11.7 / 10.5 |
| v2 | 228 | 17.5 | 18.1 | 6.0 | 5.9 | 11.4 / 10.5 |
| v3 | 228 | 16.5 | 19.1 | 6.0 | 5.9 | 11.3 / 10.5 |
| v4 | 228 | 22.7 | 23.0 | 5.9 | 6.0 | 11.2 / 10.6 |
| v5_final | 228 | 22.7 | 24.6 | 6.0 | 6.0 | 11.2 / 10.6 |
