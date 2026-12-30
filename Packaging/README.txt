Études ouvertes RN-64 @VERSION@

(English follows Japanese.)

==============================================================================
日本語
==============================================================================

RN-64 は、パッドどうしが響き合うドラムキットのシンセサイザーです。
64 個のパッドと、5 つのキットを内蔵しています。録音した音は使わず、すべて計算で鳴らします。

■ 動く環境
- Windows 10 / 11（64 ビット）
- AVX2 に対応した CPU（2015 年ごろ以降の多くの PC。対応していないと動きません）
- VST3 プラグインを使える DAW（Reaper、Ableton Live、Cubase、FL Studio、Bitwig など）
  DAW がなくても、Standalone 版（RN-64.exe）で単体で鳴らせます。
- MIDI キーボードや電子ドラム（なくても、マウスや PC のキーボードで叩けます）

■ 入れ方（インストーラー: RN-64-@VERSION@-win64-setup.exe）
1. DAW を閉じます。
2. インストーラーを開き、画面の案内に沿って進めます。
   VST3 プラグインと Standalone 版の、片方だけを入れることもできます。
   Windows の警告が出たときは、下の「Windows の警告」をご覧ください。
3. DAW を起動して、プラグインを探し直します（DAW によっては「再スキャン」が必要です）。
   インストゥルメント（音源）の扱いで、「Etudes ouvertes」の「RN-64」として表示されます。
Standalone 版とマニュアルは、スタートメニューの「Etudes ouvertes」から開けます。
新しい版は、そのまま上から入れられます。

■ 入れ方（zip: RN-64-@VERSION@-win64.zip）
zip を展開する前に、zip を右クリック →「プロパティ」→「全般」タブの下にある「セキュリティ」欄の
「許可する」にチェック →「OK」としてください（この欄がなければ不要です）。

VST3 プラグイン:
1. DAW を閉じて、zip を展開します。
2. 「VST3」の中の「Etudes ouvertes」フォルダーを、中身ごと次のフォルダーにコピーします
   （管理者の許可を求められたら許可してください）。
     C:\Program Files\Common Files\VST3
   コピーした後は、次のようになります。
     C:\Program Files\Common Files\VST3\Etudes ouvertes\RN-64.vst3
   「RN-64.vst3」はフォルダーです。中に同じ名前のファイルがありますが、VST3 の決まりの形なので、
   フォルダーのまま動かさずにお使いください。
3. DAW を起動して、プラグインを探し直します。

Standalone 版:
- 「Standalone」の中の RN-64.exe を、好きな場所に置いて起動します。

■ 音の出力と MIDI（Standalone 版）
ウィンドウ左上の「Options」→「Audio/MIDI Settings...」で選びます。

■ 鳴らし方
- 画面のパッドをクリックします（下の方ほど強い音）。
- PC のキーボードでは、下の段から Z X C V / A S D F / Q W E R / 1 2 3 4。← → で面（A〜D）を替えます。
- MIDI では、A の面がノート 36〜51、B が 52〜67、C が 68〜83、D が 84〜99 です。
- 上の「Factory Kit」のボタンから、ほかの内蔵キットを選べます。

■ 大事なこと
- 保存したキットとパッドは、最初は次のフォルダーに入ります。
    ドキュメント\Etudes ouvertes\RN-64
- RN-64 の画面を選んでいる間は、上の「鳴らし方」のキーを RN-64 が受け取り、DAW には届きません。
  DAW のショートカットを使うときは、DAW の画面をクリックしてから押してください。
- Density を上げたパッドをたくさん同時に鳴らすと、CPU を多く使います。音が途切れるときは、
  オーディオのバッファを大きくしてください。

■ Windows の警告
RN-64 は個人の無料配布のため、コード署名をしていません。
そのため、インストーラーや Standalone 版を開くと「Windows によって PC が保護されました」と出たり、
管理者の許可の画面に「不明な発行元」と出たりします。
下の「ソースと問い合わせ」の GitHub から落としたものであれば、「詳細情報」→「実行」で開けます。
Windows 11 の「スマート アプリ コントロール」がオンだと、開けないことや、
DAW がプラグインを読み込めないことがあります。

■ 外し方
- インストーラーで入れたとき: Windows の「設定」→「アプリ」→「インストールされているアプリ」で
  RN-64 をアンインストールします。保存したキットとパッド、設定は残ります。
- zip から入れたとき: C:\Program Files\Common Files\VST3\Etudes ouvertes の「RN-64.vst3」フォルダーと、
  置いた RN-64.exe を削除します。
設定も消すときは、次のフォルダーも削除します。
  %APPDATA%\Etudes ouvertes\RN-64
  %APPDATA%\RN-64（Standalone 版の音の出力と MIDI の設定）
保存したキットとパッドも消すときは、次のフォルダーを削除します。
  ドキュメント\Etudes ouvertes\RN-64

■ 使い方
同梱の「RN-64 Manual (日本語).html」をブラウザーで開いてください。
画面のつまみにマウスを重ねると、そのつまみの説明が出ます。右下の「JA / EN」で英語の表示に切り替えられます。

■ ソースと問い合わせ
RN-64 は、GNU Affero General Public License 第 3 版（AGPLv3）で公開しているフリーソフトウェアです。
ソース、最新版、不具合の報告や要望（Issues）は、次の場所です。
  https://github.com/etudesouvertes/RN-64
個別のご質問への回答や、不具合の修正の時期はお約束できません。

■ ライセンス
RN-64 Copyright (C) 2026 Études ouvertes
- RN-64: AGPLv3（LICENSE.txt）。無料で使え、改変・再配布もできます。
  改変したものを配るときは、同じ AGPLv3 でソースも公開してください。
- 本ソフトウェアは無保証です。使ったことによる損害について、作者は責任を負いません。
- RN-64 で作った音やキットのファイルは、ご自由にお使いください（AGPLv3 は、作った音には及びません）。
- 使っている部品（JUCE、VST3 SDK など）のライセンスは THIRD-PARTY.txt にあります。
- Études ouvertes のロゴ（Standalone 版のアイコンと About の画面）は AGPLv3 の対象外です。
  (C) 2026 Études ouvertes. All rights reserved. 改変版を配るときは、ロゴを外すか差し替えてください。

■ 商標など
- VST は Steinberg Media Technologies GmbH の商標です。
- Windows は Microsoft Corporation の商標です。

==============================================================================
English
==============================================================================

RN-64 is a drum kit synthesizer whose pads resonate with each other.
It has 64 pads and five built-in kits. Every sound is calculated; no samples are used.

■ Requirements
- Windows 10 / 11 (64-bit)
- A CPU with AVX2 (most PCs since around 2015; it does not run without it)
- A DAW that hosts VST3 plug-ins (Reaper, Ableton Live, Cubase, FL Studio, Bitwig, etc.)
  Without a DAW, you can play the Standalone version (RN-64.exe) on its own.
- A MIDI keyboard or drum pads (optional; you can also play with the mouse or your computer keyboard)

■ Installation (installer: RN-64-@VERSION@-win64-setup.exe)
1. Close your DAW.
2. Open the installer and follow the steps. You can install only the VST3 plug-in or only the Standalone version.
   If Windows shows a warning, see "Windows warnings" below.
3. Start your DAW and let it rescan plug-ins (some DAWs need a manual "rescan").
   It appears as an instrument: "RN-64" by "Etudes ouvertes".
The Standalone version and the manual are in the Start menu under "Etudes ouvertes".
Install a new version over the old one.

■ Installation (zip: RN-64-@VERSION@-win64.zip)
Before extracting the zip, right-click it -> Properties -> on the General tab, tick "Unblock" next to
"Security" at the bottom -> OK (if there is no such option, skip this step).

VST3 plug-in:
1. Close your DAW and extract the zip.
2. Copy the "Etudes ouvertes" folder inside "VST3", with its contents, into the folder below
   (allow administrator access if asked).
     C:\Program Files\Common Files\VST3
   After copying, you should have:
     C:\Program Files\Common Files\VST3\Etudes ouvertes\RN-64.vst3
   "RN-64.vst3" is a folder. It contains a file with the same name; this is the standard VST3 layout,
   so keep the folder as it is.
3. Start your DAW and let it rescan plug-ins.

Standalone version:
- Put RN-64.exe from the "Standalone" folder anywhere you like and run it.

■ Audio output and MIDI (Standalone)
Choose them under "Options" -> "Audio/MIDI Settings..." at the top left of the window.

■ How to play
- Click a pad on the screen (lower on the pad is louder).
- On the computer keyboard, from the bottom row up: Z X C V / A S D F / Q W E R / 1 2 3 4.
  Left / Right switch between banks A to D.
- Over MIDI, bank A is notes 36-51, B 52-67, C 68-83 and D 84-99.
- Click the "Factory Kit" button at the top to choose another built-in kit.

■ Important
- Kits and pads you save go to this folder at first:
    Documents\Etudes ouvertes\RN-64
- While the RN-64 window has keyboard focus, RN-64 receives the keys listed above and your DAW does not.
  To use a DAW shortcut on these keys, click the DAW window first.
- Many pads with high Density ringing at once use a lot of CPU. If the sound drops out,
  use a larger audio buffer.

■ Windows warnings
RN-64 is distributed free by an individual and is not code-signed.
When you open the installer or the Standalone version, Windows may show "Windows protected your PC",
and the administrator prompt may show "Unknown publisher".
If you downloaded it from the GitHub page under "Source code and contact", click "More info" -> "Run anyway".
With Windows 11 Smart App Control turned on, it may not open, or your DAW may be unable to load the plug-in.

■ Uninstalling
- If you used the installer: uninstall RN-64 in Windows Settings -> Apps -> Installed apps.
  Your saved kits, pads and settings are kept.
- If you used the zip: delete the "RN-64.vst3" folder from
  C:\Program Files\Common Files\VST3\Etudes ouvertes, and delete RN-64.exe.
To remove the settings too, delete these folders:
  %APPDATA%\Etudes ouvertes\RN-64
  %APPDATA%\RN-64 (audio and MIDI settings of the Standalone version)
To remove your saved kits and pads too, delete this folder.
  Documents\Etudes ouvertes\RN-64

■ How to use
Open "RN-64 Manual (English).html" in your web browser.
Hover over any knob to see what it does. Switch the display language with "JA / EN" at the bottom right.

■ Source code and contact
RN-64 is free software released under the GNU Affero General Public License, version 3 (AGPLv3).
The source code, the latest version, bug reports and requests (Issues) are here:
  https://github.com/etudesouvertes/RN-64
Individual replies and the timing of fixes cannot be promised.

■ License
RN-64 Copyright (C) 2026 Études ouvertes
- RN-64: AGPLv3 (LICENSE.txt). You may use it free of charge, and modify and redistribute it.
  If you distribute a modified version, publish its source code under the same AGPLv3.
- This software comes with no warranty. The author is not liable for any damage arising from its use.
- Sounds and kit files you make with RN-64 are yours to use freely (the AGPLv3 does not cover them).
- Licenses of the components used (JUCE, VST3 SDK, etc.) are in THIRD-PARTY.txt.
- The Études ouvertes logo (the Standalone icon and the About window) is not covered by the AGPLv3.
  (C) 2026 Études ouvertes. All rights reserved. Remove or replace it if you distribute a modified version.

■ Trademarks
- VST is a trademark of Steinberg Media Technologies GmbH.
- Windows is a trademark of Microsoft Corporation.
