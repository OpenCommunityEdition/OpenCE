# SDR bloom validation

## Wider fixture glow

On Windows at 640×480, Boarding Action's ceiling lamp brightened the band
8–14 pixels outside its edge by an average of 14.7 levels on an 8-bit
scale. The same band gained 14.8 in the offline preview. The band nearest
the lamp gained about 25 levels in the renderer and 43 in the preview.
The resulting falloff leaves the lamp edge visible. Same-frame captures
also cover Derelict’s blue panels, Portent’s pink fixtures, Blood Gulch
and the walk from the lit structure onto blue snow in CMT Snow Grove.
On Sidewinder the player walked from the base lights into the open canyon.
For Sidewinder, CMT Snow Grove, Ice Fields and the MCC map Mercury Falling,
13 paired frames per map were sampled across the capture. No pixel whose
three channels started below 255 gained a channel at 255 in these samples.

On Blood Gulch the moving plasma rifle added a fringe in 12/12 sampled
frames with AA off and 12/12 with 4× MSAA. The uncharged pistol added a
fringe in 5/20 and 6/20 frames respectively, peaking at one and two 8-bit
levels. Counts measure a six-pixel band outside the moving source after
subtracting the pre-shot background glow.

| Windows, 2560×1440, 4× MSAA | Mean FPS | Mean frame time | Slowest minute FPS | Time below 60 FPS |
| --- | ---: | ---: | ---: | ---: |
| Bloom on | 604.9 | 1.653 ms | 604.0 | 0 s |
| Bloom off | 646.3 | 1.547 ms | 645.1 | 0 s |

Both 66-second runs used the same Blood Gulch view, alternating plasma,
Modern Soft 2048 and all dynamic light controls, on an RTX 5070 Ti. The
difference was 0.106 ms per frame. This single pair measures whole-frame
time. The matrix below applies to the earlier preset.

In two-player split-screen, a bright strip touched the last line of the
upper view. The lower view and HUD matched in all 91 frame pairs with AA
off and all 91 with 4× MSAA. Before the separate HDR preset was added, with HDR tone mapping enabled on an SDR
display the counter recorded zero SDR bloom passes in 1,686 frames.
Chromium WebGL 2 rendered Boarding Action and retained the menu setting
across reloads. Android built successfully. Android hardware and native
Linux gameplay have not been checked for this preset.

## Earlier narrow preset

Branch `investigate-halo2-bloom`, revision `23e73fd46`. NVIDIA GeForce RTX 5070 Ti, OpenGL driver 621.47. All 24 bloom-on runs preceded the 24 bloom-off runs. Each cell is one uncapped run with VSync off.

Blood Gulch, a fixed camera and an alternating plasma pistol or rifle projectile every 15 simulation ticks. Timing began at tick 210 and continued for 66 seconds per run. Resolution is the measured back buffer size. Dynamic lighting controls were switched together, including light occlusion and shield glow. Optional fixture, sun and distant sun shadows and per-pixel lighting were off throughout. Only emitters present in the scene contribute work.

Each pair reads **on / off**. The difference is on minus off in milliseconds per frame. It includes run-to-run variation. The slowest minute is the lowest rolling 60-second frame rate. Time below 60 counts the entire duration of each frame longer than 16.67 ms. Longest streak combines consecutive such frames.

## 640×480 · AA off

| Shadows | Lights | Mean ms | Δ ms | Mean FPS | Slowest minute FPS | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 0.436 / 0.406 | +0.031 | 2292.8 / 2465.7 | 2281.7 / 2461.4 | 0.236 / 0.000 | 236.1 / 0.0 |
| Classic 1024 | On | 0.468 / 0.452 | +0.015 | 2138.6 / 2210.3 | 2138.5 / 2209.2 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 0.627 / 0.721 | -0.093 | 1593.9 / 1387.2 | 1591.1 / 1358.0 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 0.983 / 0.798 | +0.184 | 1017.4 / 1252.5 | 1003.2 / 1251.5 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 0.826 / 0.804 | +0.023 | 1210.3 / 1244.2 | 1210.1 / 1243.0 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 0.928 / 0.894 | +0.034 | 1077.7 / 1119.1 | 1075.7 / 1119.5 | 0.000 / 0.000 | 0.0 / 0.0 |

## 640×480 · 4× MSAA

| Shadows | Lights | Mean ms | Δ ms | Mean FPS | Slowest minute FPS | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 0.458 / 0.409 | +0.049 | 2184.5 / 2444.1 | 2180.4 / 2441.2 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 0.488 / 0.466 | +0.022 | 2048.2 / 2146.6 | 2046.1 / 2148.8 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 0.657 / 0.654 | +0.003 | 1522.7 / 1529.1 | 1515.3 / 1519.7 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 0.860 / 0.953 | -0.093 | 1162.6 / 1049.5 | 1160.8 / 1032.9 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 0.823 / 0.821 | +0.001 | 1215.7 / 1217.7 | 1205.7 / 1216.5 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 0.928 / 1.100 | -0.173 | 1077.9 / 908.7 | 1075.8 / 891.9 | 0.000 / 0.000 | 0.0 / 0.0 |

## 2560×1440 · AA off

| Shadows | Lights | Mean ms | Δ ms | Mean FPS | Slowest minute FPS | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 0.868 / 1.240 | -0.372 | 1151.5 / 806.3 | 1150.7 / 806.7 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 0.882 / 0.819 | +0.063 | 1134.1 / 1220.8 | 1131.6 / 1222.4 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 1.259 / 1.261 | -0.002 | 794.5 / 793.3 | 784.7 / 793.4 | 0.614 / 0.000 | 590.6 / 0.0 |
| Modern Soft 1024 | On | 1.365 / 1.325 | +0.039 | 732.7 / 754.5 | 731.6 / 753.3 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 1.173 / 1.118 | +0.056 | 852.2 / 894.7 | 851.8 / 893.2 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 1.475 / 1.401 | +0.074 | 677.9 / 713.9 | 677.3 / 712.8 | 0.000 / 0.000 | 0.0 / 0.0 |

## 2560×1440 · 4× MSAA

| Shadows | Lights | Mean ms | Δ ms | Mean FPS | Slowest minute FPS | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 0.915 / 0.834 | +0.081 | 1092.5 / 1198.8 | 1091.0 / 1197.9 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 0.964 / 0.910 | +0.054 | 1037.8 / 1099.1 | 1036.9 / 1098.1 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 1.252 / 1.175 | +0.077 | 798.5 / 851.1 | 799.1 / 850.7 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 1.502 / 1.439 | +0.064 | 665.6 / 695.1 | 666.0 / 694.5 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 1.652 / 1.254 | +0.398 | 605.3 / 797.7 | 605.2 / 797.0 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 1.594 / 1.537 | +0.058 | 627.3 / 650.8 | 627.0 / 650.3 | 0.000 / 0.000 | 0.0 / 0.0 |

## Repeat runs

Three pairs received a second 66-second measurement after the compatibility checks. These repeats also ran with bloom on first. All three used 2560×1440 with dynamic lighting off. GPU clock sampling ran during each repeat. The original pairs remain in the tables above.

| Shadows | AA | Initial Δ ms | Repeat Δ ms | Repeat FPS on / off | Slowest minute FPS on / off | Below 60 (s) on / off | Longest streak (ms) on / off |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | -0.372 | +0.062 | 1206.4 / 1304.4 | 1207.6 / 1302.0 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | -0.002 | +0.049 | 901.0 / 942.5 | 902.2 / 943.2 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | 4× MSAA | +0.398 | +0.059 | 764.9 / 801.3 | 764.1 / 800.9 | 0.000 / 0.000 | 0.0 / 0.0 |

The Classic 1440p no-AA difference changed from -0.372 to +0.062 ms. The Modern Soft 2048 difference with 4× MSAA changed from +0.398 to +0.059 ms. The size of a whole-run frame-time difference depends on the run as well as the setting.

The original 48 runs measured 52.8 minutes of gameplay. Two bloom-on runs contained frames over 16.67 ms. Classic 1024 at 640×480 with AA and dynamic lighting off had one 236 ms frame. Modern Soft 1024 at 1440p with the same settings spent 0.614 seconds below target, including a 0.591-second streak. The other 46 runs had no such frames. The lowest sustained minute across the matrix was 605.2 FPS.

An exploratory Modern Soft run also enabled optional sun and fixture shadows. It logged fragment shader link errors. The same driver error appears in earlier testing logs. The 48 matrix runs used the stock settings for those optional shadows and their logs contained zero shader link errors. The matrix does not establish performance with those optional shadows enabled.


## Two-player split-screen on Windows

Two local players shared Blood Gulch at 640×480. A plasma rifle bolt crossed the upper player’s view. A separate controlled test replaced the world colours with black and moved a white strip along the upper view’s last row. The game drew both players’ HUDs normally. Readbacks before and after each view’s bloom pass showed a fringe inside the upper view and zero changed pixels outside its bounds. The lower view, including the HUD, matched bloom off pixel for pixel on all 91 paired frames with AA off and all 91 with 4× MSAA.

## WebGL 2 gameplay and Android coverage

Chromium rendered Boarding Action on the RTX 5070 Ti through ANGLE/D3D11. The Dynamic Lighting menu saved Bloom, a reload retained it, and switching it back off persisted. The engine drew at 1280×960 on a 960×720 canvas. Its 65 one-second gameplay samples averaged 359.95 FPS on and 359.97 FPS off. Both stayed near 360 FPS, so this run gives little resolution on the cost of the pass.

The ceiling lamp gained a visible fringe. Across three PNG captures per setting, 600,902 pixels stayed within one 8-bit level in each setting. Of these, 2,084 gained at least four levels in a channel when bloom was enabled and 0 lost four levels in a channel.

The Android guest linked and staged and the native Android libraries built. Android coverage is build-only. No Android device was available for frame-rate or visual checks.
