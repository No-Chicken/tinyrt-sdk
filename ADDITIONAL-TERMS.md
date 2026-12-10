# Additional Terms and TinyRT Application Exception

Copyright (C) 2026 No-Chicken and TinyRT contributors

The TinyRT SDK is licensed under the GNU General Public License, version 3 only
(GPL-3.0-only), see [LICENSE](LICENSE), with the additional terms below.
The English text is authoritative; a Chinese translation follows.

## 1. Additional terms under GPL-3.0 section 7

a. **Attribution (7b).** Anyone who conveys this work or a modified version must
   keep the existing copyright notices, author attributions and this file. The
   accompanying documentation, or the "About" screen of a product, must state
   that it is based on TinyRT and link to https://github.com/No-Chicken/tinyrt-sdk.

b. **Marking of modified versions (7c).** A modified version must be clearly
   marked as modified. It must not be presented as the original work, and must
   not be presented as independently developed by the modifier.

c. **Names (7e).** This license grants no rights to use the names or logos
   "TinyRT" or "Magie". A modified version must not use them in a way that
   suggests it is the official version or endorsed by the original authors.
   Factual statements such as "based on TinyRT" are permitted.

## 2. TinyRT Application Exception

As an additional permission under GPL-3.0 section 7, an **Application** may be
created, compiled and conveyed under terms of its author's choice, including
proprietary terms, without the Application being subject to the GPL.

An **Application** is software, such as a Wasm module and its `.trpkg` package,
that interacts with TinyRT only through the **Public Application Interface**:

- the guest headers and contracts in `include/` and `contracts/`;
- the package, resource and protocol formats documented in `specs/`;
- code from `templates/` and `examples/` of this SDK that is copied into an
  application project.

Output produced by the TinyRT tools from an Application (packages, AOT code,
generated headers) is not covered by the GPL merely because it was produced by
those tools.

Third-party files shipped with examples (artwork, sound, fonts, compilers in
`tools/toolchains/`) keep their own licenses as recorded next to them.

This exception does **not** apply to TinyRT and the TinyRT SDK themselves, to
modified versions of them, or to any host, firmware or product that incorporates
TinyRT. Those remain under GPL-3.0-only with the terms in section 1.

If you modify TinyRT, you may extend this exception to your version, but you
are not obliged to do so. If you do not wish to do so, delete this section from
your version.

---

# 附加条款与 TinyRT 应用例外（中文译文）

TinyRT SDK 以 GPL-3.0-only 授权，并附加以下条款。如与英文不一致，以英文为准。

## 1. GPL-3.0 第 7 条附加条款

a. **署名（7b）。** 分发本作品或修改版时，必须保留现有版权声明、作者署名和本文件，并在随附文档或产品「关于」页注明基于 TinyRT，附上 https://github.com/No-Chicken/tinyrt-sdk 。

b. **修改版标示（7c）。** 修改版必须清楚标明已修改，不得声称是原版，也不得声称是修改者独立研发。

c. **名称（7e）。** 本许可不授予「TinyRT」「Magie」名称与标志的使用权。修改版不得用它们暗示自己是官方版本或得到原作者认可。如实写「基于 TinyRT」不受限制。

## 2. TinyRT 应用例外

只通过**公开应用接口**与 TinyRT 交互的**应用**（如 Wasm 模块及其 `.trpkg` 包），作者可以自选许可创作、编译和分发，包括闭源和商用，应用本身不受 GPL 约束。

公开应用接口包括：`include/`、`contracts/` 中的头文件与契约；`specs/` 中的包、资源和协议格式；从本 SDK 的 `templates/`、`examples/` 复制进应用工程的代码。

TinyRT 工具从应用生成的产物（应用包、AOT 代码、生成的头文件）不会仅因由这些工具生成而受 GPL 约束。

示例附带的第三方文件（美术、音效、字体，以及 `tools/toolchains/` 中的编译器）仍按其旁边记录的原许可授权。

本例外**不适用于** TinyRT 与 TinyRT SDK 本身、它们的修改版，以及集成 TinyRT 的宿主、固件和产品。它们仍按 GPL-3.0-only 及第 1 节条款授权，必须开源。

修改 TinyRT 时，你可以把本例外延伸到你的版本，但没有义务这样做；不延伸时请从你的版本中删除本节。
