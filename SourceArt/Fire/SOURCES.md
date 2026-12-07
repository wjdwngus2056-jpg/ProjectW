# 화염·그을림 원본

## Flame02

- 제작자: Thomas Iche / Unity Labs Paris, Unity Technologies.
- 공개 글: https://unity.com/blog/engine-platform/free-vfx-image-sequences-flipbooks (2016-11-28).
- 원본: https://unity3d.com/files/labs/downloads/vfx/assets01/Flame02/Flame02-flipbooks.zip
- 해당 글은 공개 이미지 시퀀스와 플립북을 CC0로 제공한다고 명시한다. 라이선스: https://creativecommons.org/publicdomain/zero/1.0/
- 받은 파일의 SHA256, 격자·해상도는 `Sources.json`에 기록했다.
- 원본 TGA의 2048x1024 RGBA 픽셀과 16x4 프레임 배치를 보존하여 PNG로 저장했다. 각 프레임은 128x256이다. EXR와 Unity 프로젝트·코드는 사용하지 않았다.

## T_BurnNoise

`Scripts/PrepareFireTextures.py`로 직접 생성한 512x512 선형 RGB 마스크다. 고정 시드의 주기성 기울기 노이즈를 다중 옥타브로 합성하고 주기성 좌표 왜곡을 적용했다. R은 큰 얼룩, G는 미세 침식, B는 뒤틀린 세포 경계다. 패키지의 구현 소스를 복사하지 않았다.

방법 참고:

- https://perlin-numpy.readthedocs.io/latest/api.html
- https://dev.epicgames.com/documentation/en-us/unreal-engine/utility-material-expressions-in-unreal-engine

`Flame02-contact.png`와 `BurnNoise-channels.png`는 제작 확인용 이미지다. 게임에서 로드하는 텍스처는 `T_Flame02_16x4.png`와 `T_BurnNoise.png`를 임포트한 에셋이다.
