| Scene | Pixels | Differ | By more than 30 | Time master (s) | Time branch (s) |
|---|---:|---:|---:|---:|---:|
| test `glob025verticaltke`, height option: constant.on | 960,000 | 0 (0.0 %) | 0 | 1.15 | 1.16 |
| test `tempvertical1`, height option: constant.on | 960,000 | 3 (0.0 %) | 0 | 1.25 | 1.26 |
| test `tempvertical2`, height option: constant.on | 640,000 | 3 (0.0 %) | 0 | 1.14 | 1.18 |
| test `tempvertical3`, height option: constant.on | 640,000 | 0 (0.0 %) | 0 | 0.62 | 0.67 |
| test `tempvertical4`, height option: constant.on | 960,000 | 1 (0.0 %) | 0 | 1.03 | 1.09 |
| test `wirevertical`, height option: none (default) | 640,000 | 12,211 (1.9 %) | 11,977 | 0.22 | 0.24 |
| test `roughvertical`, height option: none (default) | 640,000 | 32,840 (5.1 %) | 30,852 | 0.23 | 0.25 |
| no height option, 12 levels | 1,080,000 | 60,108 (5.6 %) | 56,441 | 0.56 | 0.57 |
| uniform.on, dz 0.01 | 1,080,000 | 0 (0.0 %) | 0 | 0.58 | 0.58 |
| heights typed by hand (master) / level.on, exaggeration 50 (branch) | 1,080,000 | 843 (0.1 %) | 6 | 0.55 | 0.57 |
| typed heights (master) / height.path geopotential, exaggeration 50 (branch) | 1,080,000 | 10,745 (1.0 %) | 1,380 | 0.56 | 0.74 |
| same, 1000-500 hPa, exaggeration 300 | 1,080,000 | 52,914 (4.9 %) | 4,147 | 0.49 | 0.6 |
| TKE: typed heights (master) / level.on (branch) | 960,000 | 216,949 (22.6 %) | 209,284 | 1.15 | 1.19 |

level.on, files shuffled against sorted: 0 pixels differ
