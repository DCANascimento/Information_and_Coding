# Ablation study

Reference: results/rd/estudo-comp/baseline.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/estudo-comp/no-color.csv | all (19) | +18.73 | -1.145 |
| results/rd/estudo-comp/no-color.csv | ppm (12) | +29.66 | -1.813 |
| results/rd/estudo-comp/no-color.csv | pgm (7) | +0.00 | +0.000 |
| results/rd/estudo-comp/no-deadzone.csv | all (19) | +3.40 | -0.221 |
| results/rd/estudo-comp/no-deadzone.csv | ppm (12) | +3.32 | -0.208 |
| results/rd/estudo-comp/no-deadzone.csv | pgm (7) | +3.54 | -0.244 |
| results/rd/estudo-comp/no-centroid.csv | all (19) | +1.95 | -0.137 |
| results/rd/estudo-comp/no-centroid.csv | ppm (12) | +1.86 | -0.128 |
| results/rd/estudo-comp/no-centroid.csv | pgm (7) | +2.09 | -0.154 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | all (19) | +8.01 | -0.526 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | ppm (12) | +7.85 | -0.497 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | pgm (7) | +8.29 | -0.575 |

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 228 | 24.3 | 24.4 | 6.0 | 5.9 | 11.0 / 10.4 |
| no-color | 228 | 25.3 | 25.0 | 6.0 | 5.9 | 11.0 / 10.4 |
| no-deadzone | 228 | 24.9 | 24.6 | 6.0 | 5.9 | 11.0 / 10.4 |
| no-centroid | 228 | 23.9 | 23.6 | 6.0 | 5.9 | 11.0 / 10.4 |
| no-deadzone-no-centroid | 228 | 25.2 | 25.1 | 6.0 | 5.9 | 11.0 / 10.4 |
