# Études ouvertes RN-64

パッドどうしが響き合うドラムキットのシンセサイザーです（Windows・VST3 / Standalone）。**試作の段階**です。

名前の由来：**R**esonant **N**etwork（共鳴のつながり）と、目標のパッド数 **64**。

キックを叩くとスネアの響き線が震え、金属の板が薄く鳴ります。録音した音は使わず、すべて計算で鳴らします。

## 今できること（0.1.0）
- パッド 3 つ：Kick（MIDI 36）、Snare（38）、Metal（42）。どれも同じ仕組みで、つまみで膜から金属の板まで連続に変えられます。
- **Resonance**：パッドどうしの響き合いの強さ。0 % で、ふつうの独立したドラムになります。
- パッドごとに 12 個のつまみ。**Send** は共鳴への参加の度合い、**Mass** は重さ（軽いほど、ほかのパッドに揺らされやすい）です。
- 画面のパッドは、いま揺れている大きさで光ります。叩いていないパッドの共鳴も見えます。
- 演奏は MIDI、マウス（パッドの下の方ほど強い）、PC キーボードの Z・X・C で。

## 動く環境
Windows 10 / 11（64 ビット）、AVX2 に対応した CPU。

## ビルド
[開発メモ](docs/development.md)をご覧ください。

## ライセンス
[GNU Affero General Public License v3](LICENSE)（AGPLv3）。Études ouvertes のロゴ（[Resources/Icons](Resources/Icons/README.md)）は対象外です。
