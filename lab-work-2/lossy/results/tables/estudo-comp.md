# Ablation study

Reference: results/rd/estudo-comp/baseline.csv   (PSNR range 25-50 dB)

| compared with | images | BD-rate (%) | BD-PSNR (dB) |
|---|---|---:|---:|
| results/rd/estudo-comp/no-color.csv | all (19) | +17.22 | -1.121 |
| results/rd/estudo-comp/no-color.csv | ppm (12) | +27.26 | -1.774 |
| results/rd/estudo-comp/no-color.csv | pgm (7) | +0.00 | +0.000 |
| results/rd/estudo-comp/no-deadzone.csv | all (19) | +3.00 | -0.214 |
| results/rd/estudo-comp/no-deadzone.csv | ppm (12) | +2.91 | -0.199 |
| results/rd/estudo-comp/no-deadzone.csv | pgm (7) | +3.14 | -0.239 |
| results/rd/estudo-comp/no-centroid.csv | all (19) | +1.85 | -0.141 |
| results/rd/estudo-comp/no-centroid.csv | ppm (12) | +1.74 | -0.129 |
| results/rd/estudo-comp/no-centroid.csv | pgm (7) | +2.05 | -0.162 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | all (19) | +7.18 | -0.514 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | ppm (12) | +7.03 | -0.485 |
| results/rd/estudo-comp/no-deadzone-no-centroid.csv | pgm (7) | +7.43 | -0.564 |

| codec | runs | enc (ms) | dec (ms) | enc mem (MB) | dec mem (MB) | peak enc / dec (MB) |
|---|---:|---:|---:|---:|---:|---:|
| baseline | 228 | 17.8 | 20.3 | 6.1 | 6.0 | 11.4 / 10.6 |
| no-color | 228 | 18.1 | 20.2 | 6.1 | 6.0 | 11.3 / 10.6 |
| no-deadzone | 228 | 18.2 | 20.6 | 6.1 | 6.0 | 11.5 / 10.6 |
| no-centroid | 228 | 17.8 | 20.3 | 6.1 | 6.0 | 11.4 / 10.6 |
| no-deadzone-no-centroid | 228 | 18.3 | 20.8 | 6.1 | 6.0 | 11.5 / 10.6 |
