# CopyCoach 서드파티 고지 / Third-party notices

CopyCoach 자체 코드는 MIT(`LICENSE`, © 2026 sbkong)입니다. 배포 zip 전체는 아래 9번(Steinberg ASIO SDK, GPL 3.0 선택지)
때문에 **GPL 3.0** 조건으로 배포합니다(`licenses/GPL-3.0.txt`). 각 구성 요소의 라이선스 원문은 `licenses/` 폴더에
있고, 아래 항목이 그 파일을 가리킵니다. 버전은 2026-11-29 빌드 입력(vcpkg 매니페스트 상태 파일, 서브모듈, 내려받은
패키지)에서 읽은 값입니다.

CopyCoach's own code is MIT (`LICENSE`, © 2026 sbkong). The distributed zip as a whole is offered under the
**GPL 3.0** (`licenses/GPL-3.0.txt`) because of item 9 (the Steinberg ASIO SDK under its GPL 3.0 option). The
licence texts live in `licenses/`; each item below names its file. Versions were read from the build inputs on
2026-11-29.

## 1. 실행 파일에 컴파일된 것 / Compiled into copycoach.exe

1. **Verovio 6.3.0** — 악보·탭 조판 / music notation engraving
   Copyright © the Verovio authors (https://github.com/rism-digital/verovio)
   GNU Lesser General Public License v3.0 — `licenses/LGPL-3.0.txt`
   정적으로 링크했고, 빌드 스크립트와 서브모듈 소스를 공개 저장소에서 그대로 쓸 수 있습니다.
   Linked statically; the build script and the submodule source are in the public repository.
   고친 파일 / modified file: `third_party/verovio-patches/setscoredeffunctor.cpp`는 Verovio 6.3.0의
   `src/setscoredeffunctor.cpp`에 한 군데를 고친 사본이며 원본 대신 컴파일됩니다(무엇을 고쳤는지는 그 폴더의
   `README.md`). LGPL-3.0 그대로입니다. / a copy of Verovio 6.3.0's file with one change, compiled in place of
   the original (the folder's `README.md` says what); still LGPL-3.0.
   Verovio 안에 함께 컴파일된 것 / bundled inside Verovio:
   - pugixml — Copyright © 2006-2026 Arseny Kapoulkine — MIT
   - jsonxx — Copyright © 2010 Hong Jiang — MIT
   - miniz-cpp (`zip_file.hpp`) — Copyright © 2014-2017 Thomas Fussell — MIT
   - tuning-library — Copyright © 2019-2020 Paul Walker — MIT
   - midifile — Craig Stuart Sapp (http://midifile.sapp.org) — 서브모듈에 라이선스 파일이 없어 원 저장소 기준 BSD-2-Clause
     / no licence file in the submodule; BSD-2-Clause per the upstream repository
   - crc — Copyright © 2000 Michael Barr — public domain
   - dirent for Windows — Copyright © 2006-2012 Toni Ronkko — MIT
   (Humdrum·PAE·ABC·DARMS 입력기는 빌드에서 뺐습니다 / the Humdrum, PAE, ABC and DARMS importers are compiled out.)

2. **nlohmann/json 3.12.0** — JSON 읽기·쓰기 / JSON
   Copyright © 2013-2025 Niels Lohmann — MIT — `licenses/nlohmann-json/copyright`

3. **Signalsmith Stretch 1.1.0 · Signalsmith DSP 1.6.2** — 감속·피치 보정 / time stretching and pitch shifting
   Copyright © 2022 (Stretch) · 2021 (DSP) Geraint Luff / Signalsmith Audio Ltd. — MIT — `licenses/signalsmith-stretch/copyright`,
   `licenses/signalsmith-dsp/copyright`

4. **Lucide 1.61.0** — UI 아이콘 24개(Qt 리소스) / 24 UI icons as Qt resources
   Copyright © 2026 Lucide Icons and Contributors — ISC — `licenses/lucide/LICENSE`
   그중 Feather에서 온 아이콘(chevron-down/left/right/up, command, headphones, square)은 MIT(Feather,
   Copyright © 2013-present Cole Bemis), 같은 파일에 함께 있습니다.
   The Feather-derived icons among them are MIT; both texts are in that file.

## 2. 함께 배포되는 DLL / DLLs shipped next to the executable

5. **Qt 6.12.0** — UI 프레임워크 / UI framework (Qt6Core · Qt6Gui · Qt6Widgets · Qt6Svg · Qt6Network · Qt6PrintSupport
   + `platforms/ imageformats/ iconengines/ styles/ tls/ networkinformation/ generic/` 플러그인)
   Copyright © The Qt Company Ltd. and other contributors — GNU Lesser General Public License v3.0 —
   `licenses/LGPL-3.0.txt`. 동적으로 링크했습니다 / linked dynamically.
   Qt 안에 포함된 서드파티 구성 요소의 고지는 Qt 문서 "Licenses Used in Qt"(https://doc.qt.io/qt-6/licenses-used-in-qt.html)에
   있습니다 / third-party components inside Qt are listed in the Qt documentation.

6. **FFmpeg 9.0.2** (avcodec-63 · avformat-63 · avutil-61 · swresample-7 · swscale-10) — 음원·영상 디코딩 / decoding
   Copyright © the FFmpeg developers — GNU Lesser General Public License v2.1 or later — `licenses/ffmpeg/copyright`
   LGPL 구성으로 빌드했습니다(`--enable-gpl`·`--enable-nonfree` 없음; avcodec·avformat·swresample·swscale만, vcpkg).
   Built as an LGPL configuration (no `--enable-gpl` or `--enable-nonfree`; avcodec, avformat, swresample, swscale only).

7. **FluidSynth 2.6.1** (libfluidsynth-3.dll) — 사운드폰트 재생 / soundfont synthesis
   GNU Lesser General Public License v2.1 or later — `licenses/fluidsynth/copyright`
   안에 컴파일된 **gcem 1.18.0** — Apache License 2.0 — `licenses/gcem/copyright`

8. **libsndfile 1.2.2** (sndfile.dll) — 오디오 파일 읽기·쓰기 / audio file I/O
   GNU Lesser General Public License v2.1 or later — `licenses/libsndfile/copyright`
   libsndfile이 쓰는 코덱 / codecs it loads:
   - FLAC 1.5.0 (FLAC.dll) — Copyright © 2000-2009 Josh Coalson, 2011-2025 Xiph.Org Foundation — BSD-3-Clause — `licenses/libflac/copyright`
   - libogg 1.3.6 (ogg.dll) — Copyright © 2002 Xiph.org Foundation — BSD-3-Clause — `licenses/libogg/copyright`
   - libvorbis 1.3.7 (vorbis.dll · vorbisenc.dll) — Copyright © 2002-2020 Xiph.org Foundation — BSD-3-Clause — `licenses/libvorbis/copyright`
   - Opus 1.6.1 (opus.dll) — Copyright © 2001-2023 Xiph.Org, Skype Limited, Octasic, and other contributors — BSD-3-Clause — `licenses/opus/copyright`
   - mpg123 1.33.7 (mpg123.dll) — Copyright © 1995-2020 by Michael Hipp and others — GNU Lesser General Public License v2.1 or later — `licenses/mpg123/copyright`
   - LAME 3.100 (libmp3lame.dll) — GNU Lesser General Public License v2.0 — `licenses/mp3lame/copyright`

9. **PortAudio 19.7** (portaudio.dll) — 오디오 장치 입출력 / audio device I/O
   Copyright © 1999-2006 Ross Bencina and Phil Burk — MIT — `licenses/portaudio/copyright`
   같은 DLL에 **Steinberg ASIO SDK 2.3.4**의 호스트 코드가 컴파일되어 있습니다(ASIO 장치 지원). ASIO SDK는 Steinberg
   독점 라이선스 또는 GPL 3.0 중 하나로 쓸 수 있고, CopyCoach는 **GPL 3.0 선택지**를 씁니다. 이것이 배포물 전체를
   GPL 3.0으로 내는 이유입니다 — `licenses/asiosdk/copyright`, `licenses/GPL-3.0.txt`
   The Steinberg ASIO SDK 2.3.4 host code is compiled into the same DLL. The SDK is dual-licensed (proprietary
   Steinberg licence or GPL 3.0); CopyCoach uses the GPL 3.0 option, which is why the whole distribution is GPL 3.0.

10. **libsamplerate 0.2.2** (samplerate.dll) — 리샘플링 / resampling
    Copyright © 2012-2016, Erik de Castro Lopo — BSD-2-Clause — `licenses/libsamplerate/copyright`

11. **SQLite 3.54.1** (sqlite3.dll) — 연습 기록 저장 / practice statistics store
    Public domain — `licenses/sqlite3/copyright`

12. **ONNX Runtime 1.31.0** (onnxruntime.dll · onnxruntime_providers_shared.dll) — 모델 추론 / model inference
    Copyright © Microsoft Corporation — MIT — `licenses/onnxruntime/LICENSE`, 포함된 서드파티 고지
    `licenses/onnxruntime/ThirdPartyNotices.txt`
    **ONNX Runtime WebGPU Execution Provider 0.4.0** (onnxruntime_providers_webgpu.dll) — GPU 가속 / GPU acceleration
    Copyright © Microsoft Corporation — MIT — `licenses/onnxruntime-webgpu/LICENSE`, 안에 든 Dawn(BSD-3-Clause) 등은
    `licenses/onnxruntime-webgpu/ThirdPartyNotices.txt`
    같은 패키지가 함께 넣어 주는 두 DLL / two DLLs that package ships alongside:
    - dxcompiler.dll — **DirectX Shader Compiler** — Copyright © Microsoft Corporation and the LLVM project —
      University of Illinois/NCSA Open Source License — `licenses/directx-shader-compiler/LICENSE-LLVM.txt`
    - dxil.dll — DirectX Shader Compiler의 서명된 검증기 / the signed DXIL validator — Microsoft Software License Terms
      (재배포 가능 코드; 원문은 Microsoft.Direct3D.DXC 1.9.2609.5 패키지에서 가져옴) —
      `licenses/directx-shader-compiler/LICENSE-MS.txt`. 이 파일은 오픈소스가 아니며 그 약관대로만 쓸 수 있습니다.
      This file is not open source; it is distributable under, and only under, those Microsoft terms.

## 3. 데이터 파일 / Data files

13. **악보 기호 윤곽선 / music symbol outlines** (`data/verovio/`)
    Verovio가 글꼴 파일에서 뽑아 둔 글리프 XML만 배포하고, 글꼴 파일(.otf/.ttf) 자체는 넣지 않았습니다.
    Only the glyph XML that Verovio extracts from the fonts is shipped; the font files themselves are not.
    - **Bravura 1.392** — Copyright © 2021, Steinberg Media Technologies GmbH (http://www.steinberg.net/), with Reserved
      Font Name "Bravura". Designed by Daniel Spreadbury et al. — SIL Open Font License 1.1 — `licenses/fonts/OFL-1.1.txt`
      (Verovio가 SMuFL 이름표를 이 글꼴에서 만들기 때문에 항상 읽습니다 / always loaded: Verovio builds its SMuFL
      name table from it)
    - **Leipzig 5.2.102** — Created by Etienne Darbellay, Jean-Francois Marti, Laurent Pugin, and Klaus Rettinghaus —
      SIL Open Font License 1.1 — `licenses/fonts/OFL-1.1.txt` (악보에 실제로 그리는 글꼴 / the font the score is drawn with)
    - **Liberation** 텍스트 메트릭 / text metrics (`data/verovio/text/`) — originally designed by Steve Matteson
      (Verovio `fonts/README.md`) — SIL Open Font License 1.1 — `licenses/fonts/OFL-1.1.txt` (글자 상자 크기만 / box
      metrics only)

14. **MuseScore_General.sf3 0.2** (`sounds/`) — 기타·피아노·클릭 음색 / instrument sounds
    FluidR3 by Frank Wen © 2000-02 · FluidR3Mono by Michael Cowgill © 2014-17 · MuseScore_General adaptation by
    S. Christian Collins © 2018-19 · Temple Blocks by Ethan Winer © 2002 · Drumline Cymbals by Michael Schorsch © 2016
    MIT — `sounds/MuseScore_General_License.md`, `licenses/musescore-general/MuseScore_General_License.md`

15. **Basic Pitch** 음 예측 모델 `nmp.onnx` (`data/models/basic_pitch/`) — 음 예측 / note prediction
    Copyright © 2022 Spotify AB — Apache License 2.0 — `licenses/basic-pitch/LICENSE`

16. 메트로놈 소리(`sounds/metronome/`), 루틴 정의(`data/routines/`), UI 데이터(`data/ui/`)는 CopyCoach 자체 파일입니다(MIT).
    The metronome sounds, routine definitions and UI data are CopyCoach's own (MIT).

16b. **Radix Colors 3.0.0** 색 스케일 값(`data/ui/theme-*.json`의 `rx-*` 원시 토큰) — UI 크롬 색 / chrome colours
    Copyright © 2021 Radix — MIT — `licenses/radix-colors/LICENSE` (원본 CSS는 `docs/ui/tokens/radix/`, 2026-12-04;
    값만 읽어 토큰 JSON으로 만듭니다 / only the colour values are read into the token JSON)

16a. **Poly Haven 나무 텍스처 3장**(Qt 리소스 `ui/wood/*.png`) — 지판 나뭇결 / fingerboard grain
    Flamed Black Veneer · Rosewood Veneer 02 · White Maple Veneer, by Jenelle van Heerden (https://polyhaven.com)
    CC0 1.0 Universal — `licenses/polyhaven/README.md`(출처·변환 방법 / sources and how the maps were made)
    사진의 명암 차만 담은 결 지도로 변환해 넣었고, 색은 앱 토큰이 입힙니다 / converted to luminance-only grain maps; the
    colour comes from the app's tokens.

## 4. 첫 사용 때 내려받는 모델 / Models downloaded on first use

배포물에는 없고, 사용자가 해당 기능을 처음 켤 때 CopyCoach의 GitHub Releases에서 받습니다. 변환 스크립트는
`tools/models/`에 있습니다. / Not in the zip; fetched from CopyCoach's GitHub Releases when the feature is first
used. The conversion scripts are in `tools/models/`.

17. **Beat This!** (CPJKU) — 박·다운비트 / beats and downbeats — MIT — release `models-beat-this-1`
18. **ChordMini** (ChordNet 2E1D) — 코드 예측 / chord prediction — Copyright © 2026 ChordMini contributors — MIT —
    release `models-chordmini-1`
19. **Spleeter 4stems** (Deezer) — 스템 분리 / stem separation — MIT (논문 명시 / per the JOSS paper
    10.21105/joss.02154) — release `models-spleeter-1`

## 5. 아직 번들하지 않은 것 / Not bundled yet

Pretendard · JetBrains Mono 글꼴 파일은 계획(PLAN §4)에 있지만 아직 배포물에 없습니다(Liberation Serif는 2026-12-03 계획에서 뺐음: 악보 텍스트도 UI 글꼴). 넣을 때 이
문서와 `licenses/fonts/`에 추가합니다. / Planned but not yet shipped; add here when bundled.
