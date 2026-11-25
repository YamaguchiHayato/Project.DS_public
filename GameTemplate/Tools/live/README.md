# live — ウイニングライブに新しい曲を足す手順と道具

ウイニングライブ(`WinningLiveScene`)で、新しい曲を MV に寄せて作るときの手順と、
そのときに使った調べもの・撮影の道具(Python)です。

- 設定の項目の意味は、ファイルの中のコメントが正です。
  - `Game/Assets/data/winningLive.json`(踊り手・曲・カメラ・ステージ・終演)
  - `Game/Assets/data/liveLight.json`(照明・ステージの材質・画面の映像・特効)
- この README は「どの順に作り、どう詰めるか」をまとめたものです。
- 道具は Python 3.8 以降で動きます。`gsheet.py` と `livecap6.py` だけ Pillow を使います。

## 0. 置き場所

| 何を | どこに |
| --- | --- |
| 版権のある素材(曲・モデル・モーション・ステージ) | `Game/Assets/local/`(.gitignore 済み。リポジトリに入れない) |
| 曲ごとの設定 | `Game/Assets/local/<曲>/live.json` と `light.json`(ひな形は `template/`) |
| どの曲を流すか | `Game/Assets/data/winningLive.local.json` の `"song": "Assets/local/<曲>"` |

発表用(共有)の設定に戻すときは、`winningLive.local.json` の `"enabled"` を `false` にします。

## 1. 素材を調べる

配布元の ReadMe を読み、次の道具で中身を確かめます。分かったことは `live.json` の頭のコメントに書きます。

```bat
python vmdinfo.py dance.vmd camera.vmd song.wav
python pmxcheck.py model.pmx face.vmd
python pmxmat.py model.pmx
```

- `vmdinfo.py` は、VMD のキーの数・最後のフレームと、wav の長さを出します。
  - 最後のフレームを曲の長さで割れば、fps(30 か 60)が分かります。
  - 60fps 版の MMD 素材は、`defaultMotionFps` / `cameraMotionFps` を 60 にします。
- `pmxcheck.py` は、腕の角度、テクスチャがあるか、表情の VMD のモーフ名がモデルと何個合うかを出します。
  - T ポーズ用の踊りを A ポーズのモデルで踊らせると、腕が体にめり込みます。そのときは `defaultMotionArmAngle: 0`。
- 「IK OFF」で作られた踊りは `defaultIk: false`。
- 表情を重ね始めるフレームに配布元の指示があれば、`faceMotionFrame` に書きます。
- 踊りを作ったモデルより脚が短いと、しゃがんだときに足が床に埋まります。そのときは `defaultMotionLegLength` に元のモデルの脚の長さを書きます。

## 2. まず動かす

1. `template/live.json` と `template/light.json` を `Game/Assets/local/<曲>/` にコピーします。
2. パス・fps・IK・腕の角度を書き換えます。
3. `winningLive.local.json` の `song` をその曲にします。
4. `python jsonc.py live.json light.json` で、ゲームと同じように読めるか確かめます。
5. ゲームでライブを流します。ライブのシーンは入るたびに設定を読み直すので、書き換えたら入り直せば反映されます。

## 3. MV と時刻を合わせる

照明・特効のきっかけは、すべて **wav の頭からの秒** で書きます。

- MV と wav の頭は、たいていずれています(スノハレの wav は頭に約18.6秒の無音がある)。
- ずれは、2か所以上の目立つ音の出だしで、MV の時刻と wav の時刻を突き合わせて求めます。
- 求めたずれ(wav = MV + ずれ)と、MV の場面の切り替わりの時刻の表を、`light.json` の頭のコメントに書きます。

| 曲 | ずれ |
| --- | --- |
| Snow halation | +18.63 |
| Dancing stars on me! | +15.69 |
| TOY DOLL | +2.53 |

## 4. ステージ

- ステージのモデルは、`live.json` の `stage` に置きます。
  - スクスタから抜き出したステージは、`scale` 0.6 前後で踊り手と釣り合います。
- テクスチャが無くて白い板になる材質や、変な光の筋は `hideMaterials` で隠します。
- 材質の名前は `pmxmat.py` で調べます。
  - どの材質がどこかを知るには、`light.json` の `stageMaterials` で1つずつ派手な色を付けて撮り分けるのが確実です。
- **カメラがステージの床の下に入るカットが無いか**、先に調べます。
  - 配布のカメラは、別のゲームのステージ用に作られていることが多いためです。

```bat
python underfloor.py camera.vmd 30 stage.pmx 0.6 床の材質名,客席の床の材質名
```

  - 出た時間を `camcuts.py` でカットの頭と終わりに合わせ、`cameraShifts` でその間だけ持ち上げます。

## 5. 照明・材質・画面・特効を MV に寄せる

`light.json` に、場面の切り替わりごとにきっかけを書きます。

| 項目 | 使いどころ |
| --- | --- |
| `cues` | ビーム、踊り手に当てる光の色、環境光(`ambient`)、縁の光(`rim`)、もや(`haze`) |
| `stageMaterials` | ステージの材質の色・明るさ。並木の点灯や色替え、LED パネル。テクスチャと遠い色は `luminance: true` |
| `stageScreens` | 画面の材質に流す映像(`tiles` 板ごとの色 / `stars` 星 / `radial` 放射)。`center`・`uvCenter` は `pmxmatext.py` で決める |
| `effects` | 特効(紙吹雪・金テープ・火花・雪・並木・ツリー・キラキラ・地面のスモーク・炎・光の滝・三日月) |
| `props`(live.json) | ステージに置く小物(おばけ・かぼちゃなど)。決めた時間だけ出し、ふわふわ揺らせる |
| `props` の大きな画面 | `screen.pmx` を置き、材質 `screen` に `stageScreens` の映像を流す(大きく映ってもよいので `hideNear: false`) |
| `depthOfField` | 奥のぼけ。踊り手にピントを合わせて奥をぼかす(並木やイルミネーションが光の玉になる)。`start` / `strength` で強さを決める |
| `audience` の `area` / `intensity` | ペンライトを並べる範囲と明るさ。カメラが客席の中に入るカットがある曲は、明るさを下げる |
| `opening`(live.json) | 曲の頭を黒い幕で隠し、MV の始まりに合わせて溶かす |

詰めるときの目安(実際に撮って分かったこと):

- 光は足し合わせて描くので、**明るいものを重ねるとすぐ白く飛びます**。
  - ビーム1本は 0.4 前後が目安です。全灯や地面のスモークは、思ったよりずっと低くします。
- 白い衣装は、踊り手に当てる光(`keyLight`)を 0.5〜0.7 にしないと飛びます。
- 色は MV のコマの画素から読み、撮ったコマの画素と比べて詰めます。
- 三日月など空に置くものは、`camclip.py` でそのカットのカメラの位置と向きを出し、そこから見える場所に置きます。
- 縁の光は、目の材質(名前・メモに eye / 目 / 瞳)には掛かりません。どの材質が目と見なされるかは `eyemat.py` で確かめます。

## 6. 撮って確かめる

見た目は、必ずゲームの画面を撮って確かめます。設定の値を見ただけで「直った」としないこと。

- 普段は、ゲームでライブを流して目で見れば十分です。
- MV と0.3秒ごとに並べて比べたいときは、`livecap6.py` で撮ります。
- そのためには、次の一時パッチを当てて Release でビルドします。**コミットはしない** でください。
  - 使い終わったら `git checkout -- Src/Scene/GameFlow.cpp Src/Scene/WinningLiveScene.cpp` で戻します。

```cpp
// GameFlow::Start の enReserveSceneID_ = EnSceneID::Title; の直後(起動したらライブへ直行)
if (getenv("DS_TEMP_START") != nullptr && getenv("DS_TEMP_START")[0] == 'l') enReserveSceneID_ = EnSceneID::WinningLive;
// WinningLiveScene::UpdateLive の ApplyLiveTime(fLiveSecond_, true); の直後(タイトルに曲の時刻を出す)
{ char szTemp[64]; sprintf_s(szTemp, "LIVE %.2f", fLiveSecond_); static HWND hTemp = GetActiveWindow(); if (hTemp == nullptr) hTemp = GetActiveWindow(); SetWindowTextA(hTemp, szTemp); }
```

```bat
python livecap6.py <Gameのフォルダ> out\toy 160
python gsheet.py out\toy sheet.jpg 60 70 6 260
```

- 撮影中は、ゲームが前面に出ます。PC を触らないこと。
  - Enter を押すとライブが終わります。
  - ほかのウィンドウの通知などが写ったコマは、すぐ消してください。
- 髪・スカートのめり込みは、引きの絵では分かりません。寄りのカットを大きくして見ます。
- 表情がおかしいときは、`facefrm.py` でそのフレームに効いているモーフを確かめます。
  - まばたきが壊れているモデルは、`copymorph.py` で「まばたき = 笑い」にしたコピーを作ります。
  - `maketest.py` で表情を順に見せる確認用の VMD を作れます。

## 7. MV と違う所を書いておく

MV と違う所は、理由と一緒に `live.json` の「MV と違う所と、その理由」の節に書きます。

- 例: カメラのデータが MV と別物、衣装のモデルが無い、ステージのモデルに大きな画面が無い。

後から見た人が、直し忘れなのか、わざとなのかを区別できるようにするためです。

## 道具の一覧

| ファイル | すること |
| --- | --- |
| `vmdinfo.py` | VMD のキーの数・最後のフレーム、wav の長さ |
| `pmxcheck.py` | PMX のテクスチャ・腕の角度・モーフ名と、表情 VMD との突き合わせ |
| `pmxmat.py` | 材質の一覧(名前・テクスチャ・面の数・メモ) |
| `pmxmatext.py` | 材質の位置と UV の範囲(`stageScreens` の `center` / `uvCenter` を決める) |
| `eyemat.py` | 縁の光を掛けない「目」と見なされる材質 |
| `camclip.py` | カメラの VMD の、指定の時刻の位置・向き・画角 |
| `camcuts.py` | カメラのカットの切れ目と、カットごとの高さ |
| `standh.py` | ステージの指定の場所の、床や屋根の高さ |
| `underfloor.py` | カメラがステージの床の下に入る時間 |
| `facefrm.py` | 表情 VMD の、指定のフレームに効いているモーフ |
| `copymorph.py` | モーフの中身を別のモーフで置き換えたコピーを書く |
| `maketest.py` | 表情を順に見せる確認用の VMD |
| `jsonc.py` | コメント入りの設定ファイルが読めるか |
| `setsong.py` | `winningLive.local.json` の曲を書き換える |
| `livecap6.py` | ライブを0.3秒ごとに撮る(上の一時パッチが要る) |
| `gsheet.py` | 撮ったコマを一覧の画像に並べる |
| `makeprops.py` | 小物(おばけ・かぼちゃ・大きな画面)の PMX を形の式から作る(`Game/Assets/modelData/live/` に出力済み。`props` で置く) |
