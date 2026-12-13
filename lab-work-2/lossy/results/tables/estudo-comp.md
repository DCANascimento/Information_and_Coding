# Ablation study

Reference: results/rd/estudo-comp/baseline.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/estudo-comp/no-color.csv | all (19) | +18.69 | -1.113 |
| results/rd/estudo-comp/no-color.csv | ppm (12) | +29.59 | -1.762 |
| results/rd/estudo-comp/no-color.csv | pgm (7) | +0.00 | +0.000 |
| results/rd/estudo-comp/no-deadzone.csv | all (19) | +3.31 | -0.209 |
| results/rd/estudo-comp/no-deadzone.csv | ppm (12) | +3.24 | -0.197 |
| results/rd/estudo-comp/no-deadzone.csv | pgm (7) | +3.43 | -0.230 |
| results/rd/estudo-comp/no-centroid.csv | all (19) | +2.17 | -0.147 |
| results/rd/estudo-comp/no-centroid.csv | ppm (12) | +2.11 | -0.140 |
| results/rd/estudo-comp/no-centroid.csv | pgm (7) | +2.28 | -0.161 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | all (19) | +6.71 | -0.431 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | ppm (12) | +6.65 | -0.413 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | pgm (7) | +6.82 | -0.462 |
| results/rd/estudo-comp/no-deblock.csv | all (19) | +3.50 | -0.202 |
| results/rd/estudo-comp/no-deblock.csv | ppm (12) | +3.37 | -0.190 |
| results/rd/estudo-comp/no-deblock.csv | pgm (7) | +3.71 | -0.222 |

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 228 | 24.0 | 25.5 | 6.1 | 6.1 | 11.4 / 10.7 |
| no-color | 228 | 24.8 | 26.3 | 6.1 | 6.1 | 11.3 / 10.7 |
| no-deadzone | 228 | 25.1 | 27.1 | 6.1 | 6.1 | 11.4 / 10.7 |
| no-centroid | 228 | 24.1 | 25.7 | 6.1 | 6.1 | 11.3 / 10.7 |
| no-deadzone-no-centroid | 228 | 28.5 | 31.1 | 6.1 | 6.1 | 11.1 / 10.6 |
| no-deblock | 228 | 29.4 | 29.9 | 6.1 | 6.1 | 11.3 / 10.7 |
