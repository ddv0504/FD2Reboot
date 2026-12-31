# FD2 Reboot

炎龍騎士團 2(염룡기사단 2)를 Unreal Engine 5.8로 옮긴 비영리 팬 프로젝트입니다. 게임의 규칙과 진행은 원작을 따르고, 그림은 새로 만들었습니다.

A non-profit fan port of 炎龍騎士團 2 (Flame Dragon Knights 2) to Unreal Engine 5.8. Rules and story follow the original, the pictures are new.

## 게임 화면 / Screenshots

| | |
|---|---|
| ![타이틀 / Title](Screenshots/1_title.jpg) | ![맵 / Map](Screenshots/2_map.jpg) |
| ![전투 / Battle](Screenshots/3_battle.jpg) | ![대화 / Dialogue](Screenshots/4_talk.jpg) |
| ![마을 / Town](Screenshots/5_town.jpg) | ![적의 등장 / Enemies](Screenshots/6_enemy.jpg) |

## 상업적 이용 금지 / No commercial use

이 저장소의 코드와 그림은 **어떤 형태로도 상업적으로 이용할 수 없습니다.** 판매, 유료 배포, 광고 수익, 상업용 제품이나 서비스에 넣는 것이 모두 금지됩니다. 비영리 이용의 조건은 [LICENSE.md](LICENSE.md)(PolyForm Noncommercial 1.0.0)에 있습니다.

**Commercial use of the code and pictures in this repository is prohibited in any form**: no sale, no paid distribution, no advertising income, no use in commercial products or services. The terms for noncommercial use are in [LICENSE.md](LICENSE.md) (PolyForm Noncommercial 1.0.0).

이 라이선스가 적용되지 않는 것 / Not covered by this licence:

- 원작 게임의 이름, 이야기, 대사, 인물, 설정: 권리는 원작의 권리자에게 있으며, 이 저장소는 그에 대한 어떤 허락도 하지 않습니다. 이 프로젝트는 원작의 권리자와 관계가 없습니다. / Name, story, script, characters and setting of the original game belong to their owners. This repository grants no rights to them and is not affiliated with the owners.
- `Source/FrameDragon/ThirdParty/NukedOPL3`: GNU LGPL 2.1
- `FD2Data/fonts` (Unifont, Neo둥근모), `FD2Data/gfx/ui/font.ttf` (Noto Serif KR): SIL Open Font License 1.1

## 실행에 필요한 것 / What you need

- 원작 게임 파일(`FD2.EXE`, `*.DAT`). **이 저장소에는 들어 있지 않습니다.** 직접 가지고 있는 원작의 폴더를 `Config/DefaultGame.ini`의 `[FD2] DataDir`에 적어 주세요. / The files of the original game are **not included**. Put the folder of your own copy into `[FD2] DataDir` of `Config/DefaultGame.ini`.
- Unreal Engine 5.8, Visual Studio (C++), Windows
- Git LFS. 그림이 약 3.3 GB입니다. / The pictures are about 3.3 GB.

`Build_FD2.bat`과 `Play_FD2.bat`에는 만든 사람 PC의 경로가 들어 있으니 자신의 경로로 바꿔 주세요. / The paths in `Build_FD2.bat` and `Play_FD2.bat` are those of the author's PC, change them to yours.
