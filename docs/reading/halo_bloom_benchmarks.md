# Windows SDR and HDR bloom benchmarks

Renderer revision `1c5aef6f6`. The locked SDR reference is `961298dd3`.

## In-game comparison

Boarding Action supplies a bright ceiling lamp against dark metal. Mercury Falling supplies a bright MCC ice surface with fine cracks. Each pair used the same world draw, camera and exposure. Windows replayed six archived SDR world frames through the new renderer. All six outputs matched the reference byte for byte, including alpha.

The first HDR strength trial (0.15) brightened the band 8–14 pixels outside the lamp by 12.3 encoded levels on the SDR output. At 0.18 the band gained 14.4 levels, compared with 14.7 for the locked SDR preset. Both trial and final used Gaussian standard deviations of 0.9% and 3% of view height. No pixel whose three channels started below 255 reached 255 in the 55 Mercury Falling frame pairs sampled on SDR output.

With Windows HDR active, the XG27ACDNG reported 240 nits paper white and a 1,015-nit peak. The engine used scRGB with GT7 and exposure 1.0. Across 25 paired lamp frames, the median outer band went from 0.90 to 2.94 nits with bloom. The core retained the same luminance. Across 19 Mercury Falling pairs the mean added luminance was 0.13 nit. All 4,370 pixel observations at or above paper white in the bloom-off image retained the same luminance in bloom-on. These figures come from the rendered signal using the display settings reported by Windows.

Blue rifle plasma on Blood Gulch gained an extra fringe in all six sampled flight ticks. The uncharged pistol's peak change in its outer fringe was a single 8-bit level on the SDR preview. In two-player split-screen a moving bright strip touched the upper player's last row. The lower view and HUD matched bloom-off in all 91 paired frames with AA off and all 91 with 4× MSAA.

Chromium WebGL 2 rendered Boarding Action with HDR and saved the Bloom switch through a reload. Windows, Web and Android built. Android coverage is build-only, and native Linux gameplay was not tested.

## Benchmark conditions

RTX 5070 Ti. Each run used Blood Gulch, the same camera, alternating plasma, seven seconds of warm-up, and 66 measured seconds with VSync and the frame cap disabled. HDR uses GT7, exposure 1.0 and SDR display output. Both presets used the same executable. The twelve dynamic-light controls were switched together. Optional sun and fixture shadows and per-pixel lighting were off across the matrix.

Pairs read **Bloom on / Bloom off**. Mean frame time is measured between presents. The slowest minute is the lowest rolling 60-second FPS. Time below 60 sums the duration of frames longer than 16.67 ms. The longest streak sums adjacent over-budget frames. Each cell is one run per setting. All 48 bloom-on cases ran before their 48 bloom-off counterparts. Each difference includes run-to-run variation. The final table repeats outliers in consecutive on/off runs.

## SDR · 640x480 · AA off

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 2171.6 / 2487.2 | 2168.9 / 2485.0 | 0.460 / 0.402 | +0.058 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 1963.8 / 2250.7 | 1961.9 / 2247.6 | 0.509 / 0.444 | +0.065 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 1270.2 / 1700.0 | 1250.0 / 1701.1 | 0.787 / 0.588 | +0.199 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 1126.0 / 1233.2 | 1124.7 / 1230.5 | 0.888 / 0.811 | +0.077 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 1389.9 / 1249.9 | 1390.8 / 1250.0 | 0.719 / 0.800 | -0.081 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 1021.4 / 1116.4 | 1021.1 / 1114.3 | 0.979 / 0.896 | +0.083 | 0.000 / 0.000 | 0.0 / 0.0 |

## SDR · 640x480 · 4× MSAA

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 2040.6 / 2356.8 | 2034.5 / 2353.1 | 0.490 / 0.424 | +0.066 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 1888.3 / 2167.8 | 1879.2 / 2163.7 | 0.530 / 0.461 | +0.068 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 1199.5 / 1548.3 | 1198.9 / 1546.7 | 0.834 / 0.646 | +0.188 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 910.4 / 1201.4 | 910.1 / 1200.4 | 1.098 / 0.832 | +0.266 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 1413.9 / 1444.8 | 1413.2 / 1440.5 | 0.707 / 0.692 | +0.015 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 832.2 / 1082.1 | 832.0 / 1081.4 | 1.202 / 0.924 | +0.278 | 0.000 / 0.000 | 0.0 / 0.0 |

## SDR · 2560x1440 · AA off

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 1125.8 / 1318.5 | 1125.2 / 1319.6 | 0.888 / 0.758 | +0.130 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 561.5 / 750.8 | 561.8 / 750.0 | 1.781 / 1.332 | +0.449 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 828.6 / 944.7 | 826.9 / 944.6 | 1.207 / 1.059 | +0.148 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 691.5 / 753.4 | 690.6 / 752.3 | 1.446 / 1.327 | +0.119 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 798.3 / 893.9 | 797.6 / 894.6 | 1.253 / 1.119 | +0.134 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 640.1 / 706.1 | 639.9 / 705.9 | 1.562 / 1.416 | +0.146 | 0.000 / 0.000 | 0.0 / 0.0 |

## SDR · 2560x1440 · 4× MSAA

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 1037.7 / 1166.5 | 1036.4 / 1163.3 | 0.964 / 0.857 | +0.106 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 965.5 / 1096.3 | 964.6 / 1095.3 | 1.036 / 0.912 | +0.124 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 516.8 / 829.4 | 516.8 / 828.2 | 1.935 / 1.206 | +0.729 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 644.9 / 687.6 | 645.1 / 686.7 | 1.551 / 1.454 | +0.096 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 741.8 / 794.9 | 741.4 / 794.1 | 1.348 / 1.258 | +0.090 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 603.3 / 541.4 | 602.4 / 541.0 | 1.657 / 1.847 | -0.189 | 0.000 / 0.000 | 0.0 / 0.0 |

## HDR · 640x480 · AA off

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 1995.4 / 2323.5 | 1997.1 / 2319.4 | 0.501 / 0.430 | +0.071 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 1870.9 / 2100.6 | 1870.6 / 2100.7 | 0.535 / 0.476 | +0.058 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 1190.7 / 1503.3 | 1167.2 / 1499.0 | 0.840 / 0.665 | +0.175 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 1075.8 / 1174.2 | 1075.3 / 1174.3 | 0.930 / 0.852 | +0.078 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 1070.1 / 1162.6 | 1070.3 / 1163.2 | 0.934 / 0.860 | +0.074 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 976.8 / 1063.2 | 975.6 / 1062.1 | 1.024 / 0.941 | +0.083 | 0.000 / 0.000 | 0.0 / 0.0 |

## HDR · 640x480 · 4× MSAA

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 2087.0 / 2291.3 | 2079.9 / 2285.4 | 0.479 / 0.436 | +0.043 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 1913.9 / 2074.0 | 1912.4 / 2073.3 | 0.523 / 0.482 | +0.040 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 1273.9 / 1540.6 | 1253.9 / 1538.9 | 0.785 / 0.649 | +0.136 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 1129.2 / 1089.8 | 1129.7 / 1083.9 | 0.886 / 0.918 | -0.032 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 1157.5 / 1417.1 | 1156.0 / 1414.0 | 0.864 / 0.706 | +0.158 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 1023.8 / 852.7 | 1022.1 / 852.1 | 0.977 / 1.173 | -0.196 | 0.000 / 0.000 | 0.0 / 0.0 |

## HDR · 2560x1440 · AA off

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 904.9 / 1028.7 | 904.4 / 1027.7 | 1.105 / 0.972 | +0.133 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 836.7 / 964.8 | 836.4 / 964.1 | 1.195 / 1.036 | +0.159 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 705.8 / 776.9 | 705.0 / 775.9 | 1.417 / 1.287 | +0.130 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 590.8 / 647.4 | 590.5 / 647.0 | 1.693 / 1.545 | +0.148 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 687.8 / 745.5 | 688.1 / 745.3 | 1.454 / 1.341 | +0.112 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 567.1 / 612.0 | 567.1 / 611.7 | 1.763 / 1.634 | +0.129 | 0.000 / 0.000 | 0.0 / 0.0 |

## HDR · 2560x1440 · 4× MSAA

| Shadows | Lights | Mean FPS | Slowest minute FPS | Mean ms | Δ ms | Below 60 (s) | Longest streak (ms) |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Classic 1024 | Off | 793.9 / 873.6 | 792.6 / 873.1 | 1.260 / 1.145 | +0.115 | 0.000 / 0.000 | 0.0 / 0.0 |
| Classic 1024 | On | 750.3 / 816.6 | 750.6 / 816.9 | 1.333 / 1.225 | +0.108 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | Off | 637.7 / 680.8 | 638.2 / 680.5 | 1.568 / 1.469 | +0.099 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 1024 | On | 541.2 / 571.7 | 540.8 / 570.9 | 1.848 / 1.749 | +0.098 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | Off | 544.0 / 655.1 | 543.5 / 654.5 | 1.838 / 1.526 | +0.312 | 0.000 / 0.000 | 0.0 / 0.0 |
| Modern Soft 2048 | On | 522.7 / 544.5 | 521.9 / 544.1 | 1.913 / 1.837 | +0.076 | 0.000 / 0.000 | 0.0 / 0.0 |

## Paired repeat

The largest mean frame-time difference and the most negative difference for each renderer were rechecked with consecutive on/off runs. All three differences changed sign. The 48 original paired differences had medians of +0.113 ms in SDR and +0.104 ms in HDR. No frame in the 96 original runs or six repeats exceeded 16.67 ms. These runs used the same scene and duration.

| Renderer and settings | Initial Δ ms | Repeat mean ms on / off | Repeat Δ ms | Repeat FPS on / off | Slowest minute FPS on / off | Below 60 s on / off | Longest streak ms on / off |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| SDR, Modern Soft 1024, Off, 2560x1440, msaa4x | +0.729 | 1.306 / 1.704 | -0.398 | 765.5 / 586.7 | 765.1 / 586.2 | 0.000 / 0.000 | 0.0 / 0.0 |
| SDR, Modern Soft 2048, On, 2560x1440, msaa4x | -0.189 | 1.653 / 1.542 | +0.111 | 605.0 / 648.3 | 604.3 / 648.1 | 0.000 / 0.000 | 0.0 / 0.0 |
| HDR, Modern Soft 2048, On, 640x480, msaa4x | -0.196 | 0.981 / 0.940 | +0.041 | 1019.7 / 1064.3 | 1018.5 / 1063.1 | 0.000 / 0.000 | 0.0 / 0.0 |
