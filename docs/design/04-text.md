# 04 · 文本：FreeType + HarfBuzz 文本栈

本分册定义字体加载、文本整形、字形光栅化、图集、布局与命中。文本是 UI 中最高频、最容易出现质量与性能问题的部分，因此单独成册。

---

## 1. 目标与约束

- 使用 **FreeType** 光栅化 + **HarfBuzz** 整形，二者以源码形式引入，编译为正式版静态库。
- 支持灰度覆盖渲染与 SDF 字形渲染两种模式，按场景自动选择。
- 支持中英混排、CJK、阿拉伯/印度系等复杂脚本（随 HarfBuzz 能力）、双向文本、字体回退、可变字体、彩色字形。
- 文本测量/布局可在 UI 线程同步完成，也可在布局 worker 上基于不可变快照异步计算；整形与光栅化可异步；图集上传在渲染线程。
- 不捆绑受版权保护的字体；仅使用系统字体与用户提供字体。

---

## 2. 架构

```text
公开 API
  FontFamily / Font / TextStyle / TextDecoration / TextLayout / TextBlock
        │
        ▼
文本引擎（内部）
  ├─ FontManager        字体枚举、加载、回退链、缓存
  ├─ Itemizer           脚本分段、双向算法、字体选择
  ├─ Shaper             HarfBuzz 整形、特性、簇映射
  ├─ Rasterizer         FreeType 灰度光栅、SDF 生成、彩色字形
  ├─ GlyphAtlas         灰度/SDF/彩色图集、LRU
  └─ TextLayout         断行、对齐、度量、命中、光标、装饰线
        │
        ▼
渲染器（分册 03）
  GlyphInstance → 实例化合批
```

依赖边界：

- FreeType/HarfBuzz 头文件只允许出现在 `src/text` 与 `src/detail`。
- 公开头文件中的字体类型均为不透明句柄（PIMPL）。
- FreeType/HarfBuzz 均为静态链接；符号默认隐藏。
- 文本模块依赖 `jewel_graphics`（`TextStyle` 携带 `Brush`、`TextDecoration` 携带 `DashStyle`），但不依赖渲染 API；把布局变成字形实例的桥（`src/text/text_scene.*`）只用到 `render/api` 的头文件类型，S3.4 的 `PaintContext` 落地后会取代它。

---

## 3. 字体模型

### 3.1 公开类型

```cpp
enum class FontWeight { Thin = 100, Light = 300, Regular = 400,
                        Medium = 500, SemiBold = 600, Bold = 700,
                        ExtraBold = 800, Black = 900 };

enum class FontStyle { Normal, Italic, Oblique };

struct FontFeature {
    std::uint32_t tag;          // OpenType tag，如 'liga'
    std::uint32_t value;        // 0/1 或变体值
};

struct FontVariation {
    std::uint32_t tag;          // 变体轴 tag，如 'wght'
    float value;                // 轴值
};

enum class FontStretch {
    UltraCondensed = 1, ExtraCondensed, Condensed, SemiCondensed,
    Normal = 5,
    SemiExpanded, Expanded, ExtraExpanded, UltraExpanded
};

enum class GenericFamily {
    SystemUI, SansSerif, Serif, Monospace, Cursive, Fantasy, Emoji, Math
};

class FontFamily {
public:
    static Result<FontFamily> fromName(std::string_view familyName);
    static Result<FontFamily> fromFile(std::string_view path, std::uint32_t faceIndex = 0);
    static FontFamily generic(GenericFamily kind);
    static FontFamily systemUI();

    std::string_view name() const;
    bool isValid() const;
};

class FontFamilyList {
public:
    FontFamilyList();
    FontFamilyList(std::initializer_list<FontFamily> families);

    FontFamilyList& add(FontFamily family);          // 追加回退
    FontFamilyList& append(const FontFamilyList& other);
    bool empty() const;
    std::span<const FontFamily> families() const;

    static Result<FontFamilyList> fromNames(
        std::initializer_list<std::string_view> familyNames);   // 未找到的族跳过并记录诊断
};

class Font {
public:
    static Font systemDefault(float size);
    static Font systemUI(float size);
    static Font fromFamily(FontFamily family, float size);
    static Font fromFamilies(FontFamilyList families, float size);

    // 字族/回退
    Font withFamilies(FontFamilyList families) const;   // 替换整个列表
    Font withPrimaryFamily(FontFamily family) const;     // 替换首选，保留回退
    Font withFallback(FontFamily family) const;          // 追加回退
    Font withFallbacks(FontFamilyList families) const;   // 替换回退列表

    // 字体属性
    Font withSize(float size) const;
    Font withWeight(FontWeight) const;
    Font withStyle(FontStyle) const;
    Font withStretch(FontStretch) const;
    Font withFeatures(std::span<const FontFeature>) const;
    Font withVariations(std::span<const FontVariation>) const;
    Font withOpticalSize(float value) const;             // 可变字体 opsz
    Font withSyntheticBold(bool enabled) const;
    Font withSyntheticOblique(bool enabled) const;

    // 查询
    FontFamilyList families() const;
    FontFamily primaryFamily() const;
    float size() const;
    FontWeight weight() const;
    FontStyle style() const;
    FontStretch stretch() const;
};
```

- `Font` 为不可变值句柄；派生方法返回新句柄。
- **字体族是首选属性**：`Font` 内部持有有序 `FontFamilyList`，第一项为首选，其余为回退。
- `withPrimaryFamily` 只替换首选；`withFamilies` 替换整个回退链；`withFallback` 追加。
- 尺寸单位为 DIP；实际像素尺寸 = `size * dpiScale`，并做子像素定位。
- `FontStretch` 对应字体的宽度轴（`wdth`），优先匹配可变字体轴或字族内的 condensed/expanded 成员。
- `FontVariation{tag, value}` 对应可变字体轴（`wght`、`wdth`、`opsz` 等）。
- 未找到字族时 `fromName` 返回 `Result` 错误；`FontFamilyList::fromNames` 跳过缺失项并记录诊断，不让整个列表失败。

#### 3.1.1 当前实现范围（M2-S2.2）

`include/jewel/text/font_family.hpp` 与 `include/jewel/text/font.hpp` 已落地，形状与上面草案一致，差异与补齐如下：

| 项 | 实现 |
| --- | --- |
| `FontFamily` 载荷 | 公有 `Source{Invalid, Name, File, Memory, Generic}` 枚举；`fromName`/`fromFile`/`generic`/`systemUI` 四个工厂 |
| `FontFamily` 身份 | `key()` 是缓存身份：`name:<小写规范名>` / `file:<路径>#<faceIndex>` / `mem:<字节数>:<fnv64>#<faceIndex>` / `generic:<枚举值>`；`operator==`/`hash()` 都基于它，因此大小写与别名解析到同一个族 |
| `FontFamily` 访问器 | `source()`/`name()`/`genericKind()`/`filePath()`/`faceIndex()`/`isValid()`；`isValid()` 仅表示"有载荷"，与"平台是否真有这个族"无关（泛型族可能解析不到任何候选） |
| `FontFamilyList` | `ctor(initializer_list)`、`add`/`append`、`empty`/`size`/`at`/`primary`/`families()`（`span`）、`fromNames`（全部缺失时报 `NotFound`）、`hash()`；`add` 忽略无效族，不去重（顺序即用户意图） |
| `Font` 身份 | `key()` 拼接族链 `key`、尺寸、字重/样式/字宽、`opsz`、合成开关、features、variations（浮点用 `to_chars`，不受 locale 影响）；`operator==`/`hash()` 基于它 |
| `Font` 有效性 | 需要至少一个族且 `size > 0`；`withSize(<=0)` 返回无效 `Font`，对无效 `Font` 调用任何 `with*` 也返回无效值，不产生"半成品" |
| 合成标志 | `syntheticBold()`/`syntheticOblique()` 是**许可**而非命令（默认 `true`）：引擎仍只在族里没有足够粗/没有斜体时合成，`FontFallbackPolicy` 还有一票否决权 |
| 数值辅助 | `makeFontTag('l','i','g','a')`、`toOpenTypeWeight`/`toOpenTypeWidth`、`fontWeightFromOpenType`（就近取整百）/`fontStretchFromOpenType` |

公开头只前置声明 `detail::FamilyData`/`detail::FontData`，载荷定义在 `src/text/font_data.hpp`，`detail::FontAccess` 作为 friend 负责取用与构造，因此公开头里不出现任何第三方类型。

### 3.2 `FontManager`

```cpp
struct FontFallbackPolicy {
    bool enabled = true;
    bool perRun = true;                 // 按脚本/覆盖切 run；false 仅用于诊断
    bool allowSyntheticBold = true;
    bool allowSyntheticOblique = true;
    bool preferColorEmoji = true;
    FontFamilyList lastResort;          // 最终尝试的字体族
};

class FontManager {
public:
    static FontManager& instance();

    Result<FontFamily> loadFromFile(std::string_view path, std::uint32_t faceIndex = 0);
    Result<FontFamily> loadFromMemory(std::span<const std::byte> data, std::uint32_t faceIndex = 0);
    Result<FontFamily> findFamily(std::string_view familyName);

    FontFamilyList systemUIFamilies();
    FontFamilyList defaultFallback(std::string_view scriptTag);
    void setFallbackChain(std::string_view scriptTag, FontFamilyList families);
    void setGlobalFallback(FontFamilyList families);

    FontFallbackPolicy fallbackPolicy() const;
    void setFallbackPolicy(FontFallbackPolicy policy);

    struct MissingGlyph {
        char32_t codepoint;
        std::string_view script;
    };
    std::vector<MissingGlyph> missingGlyphs(const Font& font, std::string_view utf8) const;

    void clearCache();
};
```

- Win32 已安装字体使用只读文件映射，映射不可用时记录警告并读入副本。显式文件与内存字体始终独立复制，与系统映射分开缓存。`FT_New_Memory_Face` 共享所属字节块，清理缓存不使已交出的字面失效。
- 系统字体枚举由平台层提供（Windows 走 DirectWrite 枚举，见分册 06），但**整形与光栅化不依赖 DirectWrite**。
- 字体族缓存键：规范化族名 + 文件哈希 + faceIndex + 变体坐标。
- 族名匹配忽略大小写与本地化别名；同族多字重/斜体作为同一 family 的成员缓存。
- 加载失败返回 `Result`，不抛异常。

#### 3.2.1 当前实现范围（M2-S2.2）

`FontManager` 是 `detail::TextEngine`（`src/text/font_manager.cpp`）的薄门面：门面只做参数整形，状态与锁都在引擎里。

| 项 | 实现 |
| --- | --- |
| 文件读取 | `platform::readFontFile()`（平台层，UTF-8 路径 → 字节），文本层不再区分平台路径编码；上限 256 MiB |
| 缓存 | `blobs_`（blobKey → 共享字节缓冲）与 `faces_`（`blobKey#faceIndex` → `shared_ptr<FontFace>`）两级强引用缓存；**没有 mmap**，家族级缓冲一次读入后由所有 face 共享（`FT_New_Memory_Face` 不复制字节），`clearCache()` 一并清空 |
| 并发 | 一把 `std::mutex` 保护两个缓存与链表；打开 face 时先放锁再解析、再抢锁插入，先到者胜，因此同一文件在多个线程只会得到一个 `FT_Face`；`FT_Face` 本身仍非线程安全，`shared_ptr` 只是共享句柄（光栅化阶段的串行化在 S2.3 补） |
| 记忆字体 | `loadFromMemory` 复制字节、以 `mem:<字节数>:<fnv64>` 作 blobKey 登记，同一份内容重复登记会复用同一 blob 与 face |
| 系统族 | `findFamily`/`fromName` 走 `platform::findSystemFontFamily`：返回每个 face 的文件 + faceIndex + 字重/字宽/斜体，作为 style 提示；真正的 style 以 face 打开后的 OS/2 表为准 |
| 泛型族 | `generic(kind)` 由平台角色候选（`FontRole`）拼装，最多合并 3 个候选族以避免加载几十个 face；`name()` 取首个候选，平台无字体时返回类别名（`system-ui`/`sans-serif`…）且不失败 |
| `systemUIFamilies` | `Ui` 角色 + `Emoji` 角色 + `Cjk` 角色依次追加，作为默认全局回退链；一个都找不到时记 `Warning`，文本将画 `.notdef`；每个角色的候选表按角色缓存（`roleCache_`），平台查询只做一次 |
| 脚本链 | `defaultFallback(script)` 先查显式覆盖，再按脚本计算内置链（`Zsye`→Emoji、`Hani`/`Hira`/`Kana`/`Hang`/`Bopo`→Cjk、`Arab`/`Syrc`/`Thaa`→Arabic、其余→系统 UI），结果按小写脚本标签缓存；`setFallbackChain` 写入同一张表，因此显式覆盖优先且不会被内置链覆盖 |
| `missingGlyphs` | 用 `itemizeText()`（见 §3.3）收集 tofu 码点并去重（码点 + 脚本），返回 `char32_t` 与脚本标签 |

### 3.3 字体回退

回退是文本栈的一等能力，不是"最后兜底"：

候选顺序：

```text
Font.families()[0]                 首选字族
Font.families()[1..n]              用户显式回退
script fallback chain              按脚本（Latn/Hani/Arab/...）的全局回退
system UI families                 系统 UI 回退
FontFallbackPolicy.lastResort      最后手段（符号/emoji 字体）
```

算法：

1. **run 切分**：按脚本、双向方向、字体覆盖把文本切成 run；同一 run 尽量使用同一字体。
2. **覆盖判定**：依次检查候选字族是否覆盖 run 中的字符；部分覆盖时在覆盖边界继续切分。
3. **字重/字宽/斜体匹配**：在字族内按最近字重、最近字宽、斜体→倾斜→正常顺序匹配；可变字体优先使用轴值。
4. **合成回退**：字族缺少粗体/斜体且允许时，使用合成粗体/合成倾斜；否则使用最近字重/样式。
5. **彩色 emoji**：`preferColorEmoji` 时优先选择 COLR/CBDT 彩色字体；否则使用单色符号。
6. **缺字**：所有候选都缺失时使用首选字体的 `.notdef`（tofu），并在调试模式记录码点与候选列表。
7. **度量稳定**：行高/基线使用段落首选字体的垂直度量；回退字形按基线对齐，避免行高跳动。
8. **缓存**：缓存键包含 `(FontFamilyList, script, weight, style, stretch, variations, text)`；回退结果不可变。
9. **用户覆盖**：`TextBlock`/`TextStyle` 的 `Font` 自带回退链，优先于全局回退；应用可替换某个脚本的全局链。

规则：

- 回退粒度是 **run**，不逐字符切换；只有覆盖边界才切分，避免基线/字距抖动。
- 首选字族缺失时跳过并记录诊断，不阻止后续回退。
- 回退字体也缺失时，尝试系统最后手段字体（如 Segoe UI Symbol / Noto Sans Symbols，若存在）。
- 回退不影响文本逻辑顺序、光标、选择与命中；字形位置由整形结果决定。

#### 3.3.1 当前实现范围（M2-S2.2）

`src/text/fallback.cpp` 落地了候选排序、run 切分、合成判定与缺字上报；整形（S2.3）之后才会在同一 run 内产生字形。决策部分只依赖 `detail::FontResolver` 接口（`covers`/`providesColorEmoji`/`matchFace`），真实实现是 `TextEngine`，单元测试用合成覆盖表，因此回退逻辑不依赖任何字体文件。

- **候选链**：`Font.families()` → `globalFallback`（默认 `systemUIFamilies()`）→ `scriptFallback(script)`（默认 `defaultFallback`）→ `policy.lastResort`；按 `FontFamily::key()` 去重并保持顺序。`Zsye` 且 `preferColorEmoji` 时，color face 稳定前置。
- **脚本表**：内置紧凑区间表（`kScriptRanges`）覆盖 Latn/Grek/Cyrl/Armn/Hebr/Arab/Syrc/Thaa/Thai/Laoo/Tibt/Mymr/Geor/Ethi/Cher/Cans/Khmr/Mong、10 种印度文字、Hani/Hira/Kana/Hang、Zinh（组合符）与 `Zsye`（emoji，含 U+1F000–1FAFF、U+2600–27BF、U+2B00–2BFF）。未命中一律 `Zyyy`。
- **继承规则**：`Zinh` 继承前一个脚本；`Zyyy` 在已有前文时继承前一个脚本。因此空格/标点/组合符不会把单词切碎；开头的 `Zyyy` run 在同族的后继 run 出现时被合并并采用后者脚本。
- **覆盖判定**：逐码点按候选顺序问 `covers`，命中即停；连续同族同脚本同 tofu 状态的码点合成一个 run。都没有命中时 run 记为 `tofu` 并回落到首选族（画 `.notdef`），同时上报缺字（码点 + 脚本，去重，首现偏移）。`TextEngine::covers()` 按（字族, 码位）记住答案：每个码位都重新枚举字族的字体面太贵（缓存冷时约 5 µs/码位），而打字每敲一下就是把整段重新问一遍——命中缓存后单次只是一次哈希查找，实测 2000 字符的分段从 10.7 ms 降到 0.34 ms。
- **合成判定**（`decideSynthesis`）：请求字重 ≥ SemiBold 且匹配到的 face 字重 < SemiBold、且 `Font` 许可、且策略允许 → `syntheticBold`；请求 Italic/Oblique 而 face 既非 italic 也非 oblique、许可与策略都允许 → `syntheticOblique`。斜体/倾斜在族内按"精确 → 近义（italic↔oblique）→ 直立"打分。
- **族内匹配**：`(样式惩罚, |字重差|, |字宽差|)` 字典序最小者胜，因此同族只差字重的 face 不会因为样式完全相同而任意选一个。
- **诊断模式**：`policy.enabled == false` 或 `policy.perRun == false` 时整段文本只用首选族、一个 run、不做覆盖检查、不产生缺字记录（用于定位"是不是回退把字换掉了"）。
- **未知**：双向算法、NFC 规范化、语言标签仍在 S2.3/S2.4 计划内；UTF-8 解码是宽容的（每个非法字节产生一个 U+FFFD，偏移仍覆盖全部输入）。

---

## 4. 文本分段与整形

### 4.1 Itemization

1. **Unicode 规范化**：内部使用 UTF-8；必要时做 NFC 规范化（可配置）。
2. **双向算法**：实现 UBA（Unicode Bidirectional Algorithm）子集，输出视觉顺序与方向 run。
3. **脚本分段**：按 Unicode Script 属性切分 run；同一 run 内脚本一致。
4. **字体选择**：按 `Font.families()` 顺序检查字形覆盖，选择首个覆盖足够比例的字体；部分覆盖时在覆盖边界切分 run。
5. **语言/特性**：根据 locale 设置 OpenType 语言标签；应用用户特性（连字、等宽数字等）。

### 4.2 HarfBuzz 整形

```text
hb_blob_t      ← 字体文件内存（共享、只读）
hb_face_t      ← blob + faceIndex
hb_font_t      ← face + 像素/设计尺寸 + 变体坐标
hb_buffer_t    ← UTF-8 文本 + script/language/direction + features
hb_shape()
  → glyph infos（glyphId, cluster, flags）
  → positions（x_advance, y_advance, x_offset, y_offset）
```

- `hb_font_t` 按（face、尺寸、变体、缩放）缓存；`hb_buffer_t` 每次整形独立（线程安全）。
- 特性：`liga`、`kern`、`calt`、`clig`、`onum`/`tnum`、`smcp` 等；默认开启排版常规特性。
- 簇（cluster）映射：保留 UTF-8 字节偏移；ligature/组合字形的簇映射到起始字节，用于光标与选择。
- 整形缓存键：`(fontId, size, variations, features, script, language, direction, text)`；LRU 上限可配置。
- 整形在 Compute 或 IO lane 执行；布局 worker/UI 线程命中缓存时同步返回，未命中时可同步整形（HarfBuzz 通常足够快）或增量布局。

### 4.3 字形定位

- 水平布局：`x = penX + x_offset`；`penX += x_advance`。
- 垂直布局（未来）：`y_advance`。
- 子像素：最终设备位置量化到 1/4 像素（可配置 1/1、1/4、1/8）；量化桶进入字形缓存键。
- 字形缩放：`size / unitsPerEm * pixelScale`；HarfBuzz 使用 26.6 或浮点缩放（优先浮点）。
- 渲染变换（拉伸/旋转/镜像/平移）作用在字形实例矩阵上；布局、光标与选择仍按逻辑文本顺序。
- 镜像文本由负行列式变换实现；SDF 字形与灰度字形均适用，不重建布局。

#### 4.2.1 当前实现范围（M2-S2.3，`src/text/shaper.cpp`）

- 通过 hb-ft 桥接（`hb_ft_font_create_referenced`）复用 S2.2 打开的 `FT_Face`：整形与光栅化看到同一份字体，度量与 kerning 不会两处不一致。
- **尺寸设置**：hb-ft 的 advance 走 `FT_Get_Advance`，需要 FT face 上已有字符尺寸；因此每次整形前先 `FT_Set_Char_Size(0, size*64)`，再把 `hb_font_set_scale(26.6)` 设成同一值，HarfBuzz 输出的 26.6 定点数除以 64 即得 DIP。缺这一步时 advance 全是 0（S2.3 首版的真实缺陷）。
- 缓存：`(FT_Face*, 26.6 尺寸) → hb_font_t`，用 `hb_font_t` 自带的 advance 缓存；`hb_buffer_t` 每次整形独立。
- 载入标志固定为 `FT_LOAD_NO_BITMAP | FT_LOAD_TARGET_LIGHT`；簇映射保持 UTF-8 字节偏移（`hb_buffer_add_utf8` 的 offset 即 run 内字节偏移），连字后多个码点共享起始字节。
- 脚本由 §3.3 的 run 标签映射为 ISO 15924（`hb_script_from_iso15924_tag`），空标签交给 `hb_buffer_guess_segment_properties`。
- `Font.features()` 直接转成 `hb_feature_t`（`liga`/`kern`/`tnum` 等，`value = 0` 即关闭）。
- 线程：整形与光栅化共用 `faceMutex()`，因为 hb-ft 会按需 `FT_Load_Glyph`，与光栅化写同一 `FT_Face`。字形/整形缓存本身在各自锁内，可并发。
- 未做：双向算法与 NFC（S2.4 之前仍按逻辑顺序），语言标签，逐 run 的 fallback 拼接（S3 起由 TextLayout 负责组装）。

---

## 5. 光栅化

### 5.1 FreeType 配置

- `FT_LOAD_TARGET_LIGHT` + 轻微 hinting（小字号锐利）；大字号可用 `FT_LOAD_NO_HINTING`。
- 轮廓字体使用 `FT_LOAD_NO_BITMAP`：不使用内嵌点阵，保证任意缩放一致。
- 彩色位图字体（CBDT/CBLC、sbix）单独走 `FT_LOAD_COLOR`，不使用 `FT_LOAD_NO_BITMAP`。
- 渲染模式：`FT_RENDER_MODE_NORMAL`（8 位灰度）；SDF 用 `FT_RENDER_MODE_SDF`。
- 子像素定位：通过 `FT_Set_Transform` 平移 26.6 定点；不启用 LCD 次像素渲染。
- Gamma：灰度值视为线性覆盖；合成在线性空间完成。

### 5.2 灰度图集（默认）

- 原生字号（设备像素尺寸）光栅化为 A8 位图，直接作为覆盖场。
- 优点：小字号最锐利、成本最低；缺点：缩放/旋转会失真。
- 适用：常规 UI 文本、无缩放动画的文本。

### 5.3 SDF 字形（按需）

- 由 FreeType 内置 SDF 渲染器（`FT_RENDER_MODE_SDF`，S2.1 编入的 `sdf`/`bsdf` 模块）生成，范围由 `spread` 决定（默认 8 像素）。
- 适用：文本缩放/旋转动画、超大字号、3D 变换、需要描边/发光的效果。
- 生成在 CPU 光栅化路径；缓存键包含字形 ID、字号桶、格式。GPU compute 生成留到 M5。
- 渲染时按分册 03 §6.3 的 SDF 路径求 coverage；边缘质量与形状一致。

### 5.4 彩色字形

- `FT_LOAD_COLOR`；支持 CBDT/CBLC 位图与 sbix（FreeType 给出 `FT_PIXEL_MODE_BGRA`）。
- 彩色字形进入 RGBA8 图集；位图是预乘 BGRA，入库时反预乘为直通 RGBA，让渲染器只用一种 straight-alpha 混合。
- COLR/CPAL v0 是矢量分层，FreeType 不负责合成：当前回退到灰度覆盖，逐层着色留到彩色 emoji 专项。
- SVG-in-OpenType（`SVG ` 表）暂不支持，回退到位图或轮廓。

### 5.5 字形缓存

```text
GlyphKey {
    fontId, glyphId, pixelSizeBucket, subpixelX, subpixelY,
    variationHash, renderMode (A8/SDF/Color), sdfRange
}
```

- 图集条目记录：页、UV、尺寸、bearing、advance、生成时间、最后使用帧。
- LRU 淘汰；当前帧使用中的条目不淘汰。
- 图集页满时新建页；页数上限可配置；超出时淘汰最旧页。

#### 5.5.1 当前实现范围（M2-S2.3）

`src/text/rasterizer.cpp`、`glyph_cache.cpp`、`glyph_atlas.cpp` 落地了灰度、SDF、彩色三条光栅化路径与缓存/图集：

| 项 | 实现 |
| --- | --- |
| 灰度 | `FT_LOAD_NO_BITMAP \| FT_LOAD_TARGET_LIGHT` → `FT_Render_Glyph(FT_RENDER_MODE_NORMAL)`，输出 `FT_PIXEL_MODE_GRAY` 单字节覆盖；bitmap 的 `pitch` 可能是负值，逐行拷贝 |
| SDF | 同一个 outline 走 `FT_Render_Glyph(FT_RENDER_MODE_SDF)`，由 S2.1 编入的 `sdf`/`bsdf` 渲染器处理，`spread` 默认 8（`Rasterizer::setSdfSpread` 可调）。**编码约定以 `freetype.h` 的 `FT_RENDER_MODE_SDF` 注释为准：`value - 128` 为负是字形外侧、为正是在内侧**（内部 `ftsdfcommon.c` 的注释写反过，别被它误导——S2.3 首版因为按反的约定写 shader，把整个 padding 区域涂成了实心块） |
| 彩色 | `FT_LOAD_COLOR`；只有 CBDT/CBLC/sbix 这类位图字体给出 `FT_PIXEL_MODE_BGRA`，此时把**预乘 BGRA 反预乘为直通 RGBA8**（渲染器只用一种 straight-alpha 混合）。COLRv0 是矢量分层，FreeType 不合成，于是 `rasterize` 回退成灰度并把 `RasterizedGlyph::format` 如实改成 `Alpha8`（`GlyphCache` 按实际格式建页，渲染器按条目格式采样） |
| 子像素 | `FT_Set_Transform` 平移 26.6 定点，量化 1/4 像素（x、y 各自成桶）；每次光栅化后复位 transform，避免污染下一次 |
| 字型度量 | `left = bitmap_left`、`top = -bitmap_top`（y 向下、相对基线），SDF 的 padding 由 FreeType 在 `bitmap_left/top` 里已补偿 |
| 缓存键 | `(FontFace*, glyphId, 像素尺寸 1/4 桶, 子像素 1/4 桶 x/y, 格式)`；`GlyphCache` 一把锁，`beginFrame` 推进 LRU 计数 |
| 图集 | 1024² 页、每格式最多 2 页；shelf allocator，条目四周留 1 px padding 防双线性采样串色；页 id **进程内唯一**（渲染器按 id+version 判定是否重传，两个 cache 实例撞 id 会让第二个场景采样到第一个的字形）；页满且达到上限时回收整页并把它的条目一起丢掉 |
| 内存 | 页缓冲是 `std::vector<std::uint8_t>`（A8/SDF 1 字节/像素，彩色 4 字节）；场景快照用 `shared_ptr` 指向页缓冲，只有 version 变化时后端才重传 |
| 快照时机 | 一帧内多次往同一页写入时，快照只能取**最后一次写入之后**的版本：`SceneComposer` 把各片段带来的页 id 收集起来，等整棵树画完再统一 `snapshotAtlasPage()`；只保留片段自带的旧快照会让新字形晚一帧才可见。页版本单调递增（回收也递增），后端据此忽略比已上传版本旧的快照 |

未做：可变字体实例坐标进入缓存键、彩色 COLR 分层合成、GPU 侧 SDF 生成、字形图集碎片整理（碎片率统计留到 M5 的预算里）。

---

## 6. 文本布局

### 6.1 `TextStyle` 与 `TextLayout`

- 设计语言通过 `style::TypeStyle` 提供字体族/字号/行高/字距/字重；文本栈不硬编码任何字体或尺寸（分册 08）。

```cpp
enum class TextAlignment { Start, Center, End, Justify };
enum class TextWrapping { NoWrap, Wrap, WrapWholeWords };
enum class TextTrimming { None, CharacterEllipsis, WordEllipsis };

enum class TextDecorationLine { Underline, Overline, Strikethrough };

struct TextDecoration {
    TextDecorationLine line = TextDecorationLine::Underline;
    Brush brush;                            // 空 = 使用前景画刷
    float thickness = 0.0f;                 // DIP；0 = 字体度量自动
    float offset = 0.0f;                    // DIP；0 = 字体度量自动
    DashStyle dash;                         // 可选虚线装饰
    bool skipInk = false;                   // 跳过下伸部（后续）
};

struct TextStyle {
    Font font = Font::systemUI(14.0f);
    Brush foreground;                       // 空 = 继承主题前景色
    float lineHeight = 1.2f;                // 倍数
    float fixedLineHeight = 0.0f;           // DIP；>0 时覆盖倍数
    TextAlignment alignment = TextAlignment::Start;
    TextWrapping wrapping = TextWrapping::Wrap;
    TextTrimming trimming = TextTrimming::None;
    std::uint32_t maxLines = 0;             // 0 = 不限
    float letterSpacing = 0.0f;             // DIP
    float wordSpacing = 0.0f;
    std::vector<TextDecoration> decorations;
};

struct TextMetrics {
    float width;                            // 对齐用的盒子宽（maxWidth 或最宽行）
    float height;
    float baseline;                         // 首行基线
    float lineHeight;
    float ascent;
    float descent;
};

struct TextLine {
    std::size_t beginByte;
    std::size_t endByte;                    // 不含换行符
    Rect bounds;
    float baseline;
    float width;                            // 不含悬挂的尾随空格
};

struct TextHitResult {
    std::size_t byteOffset;       // 最近的字节位置（总是 cluster 起点）
    bool trailing;                // 是否偏向该字节之后
    bool inside;                  // 是否落在文本区域内
};

struct TextDecorationRect {
    Rect bounds;
    TextDecorationLine line;
    std::size_t decoration;       // 索引 TextStyle::decorations
};

class TextLayout {
public:
    static TextLayout create(std::string_view utf8,
                             const TextStyle& style,
                             float maxWidth = 0.0f,
                             float dpiScale = 1.0f);

    bool empty() const;
    std::string_view text() const;
    const TextStyle& style() const;
    float dpiScale() const;
    float maxWidth() const;

    TextMetrics metrics() const;
    float width() const;
    float height() const;
    std::size_t lineCount() const;
    std::span<const TextLine> lines() const;

    TextHitResult hitTest(Point localPoint) const;
    Rect caretRect(std::size_t byteOffset, bool trailing = false) const;
    std::vector<Rect> selectionRect(std::size_t startByte, std::size_t endByte) const;
    std::span<const TextDecorationRect> decorationRects() const;

    std::size_t hash() const;               // 载荷身份，便于比较/缓存
};
```

- **`paint()` 推到 S3.4**：绘制入口需要 `PaintContext`（分册 05 §6.1）。在它落地前，`src/text/text_scene.*` 的 `buildTextScene(layout, glyphCache, origin, options)` 把布局的光栅化结果转成 `render::GlyphItem` + `AtlasPageSnapshot`，golden 测试与渲染器都走这一条路径；S3.4 的 `PaintContext::drawText` 只需换成在 `DisplayList` 上追加同样的字形。
- **OpenType 特性只存在于 `Font`**（`Font::withFeatures`/`withVariations`），`TextStyle` 不再重复携带 `features`，否则两处会不一致。
- 装饰线：

- 支持多条：下划线、上划线、删除线可同时存在；每条独立画刷、厚度、偏移、虚线样式。
- 厚度/偏移为 DIP；0 表示读取字体 `post` 表度量（缺失时使用与字号相关的保守常量）。
- 默认画刷为空时使用 `TextStyle.foreground`；主题切换时自动跟随。
- `PaintContext::drawText(layout, origin, brush)` 传入的 brush 优先于 `TextStyle.foreground`；装饰线空画刷使用解析后的前景。
- **`foreground` 由 `TextLayout` 按值携带**（`TextLayout::foreground()`，M3 去重任务补充）：前景不影响几何，所以它不在布局缓存键里，同一段文本在不同颜色下共享同一份 `LayoutData`；`layout.style().foreground` 只是"先建出这份载荷的那次调用"的样式值，绘制请不要读它，读 `layout.foreground()`。因此 `PaintContext::drawText(layout, origin)` 拿到的是本次布局声明的前景色。
- 绘制顺序：选择高亮 → 字形 → 装饰线；装饰线不改变行高/基线，不参与命中测试。
- 装饰线宽度按行裁剪（`line.width`，不含悬挂的尾随空格）；换行时每行独立绘制；虚线走 `DashStyle` 的 SDF 路径（S2.4 尚未接线）。
- `decorationRects` 已公开：`(bounds, line, decoration 索引)`，画刷/虚线由调用方按索引从 `TextStyle::decorations` 取，因此布局不需要知道画刷内容。

#### 6.1.1 当前实现范围（M2-S2.4）

- 落点：`include/jewel/text/{text_style,text_layout,text_decoration}.hpp` + `src/text/{text_layout,line_breaker,text_metrics}.cpp`，`TextLayout` 的载荷是 `src/text/text_layout_data.hpp` 里的 `LayoutData`（公开头只前置声明）。
- **位置以 cluster 为单位**：整形结果按 HarfBuzz cluster 归并成 `LayoutCluster`（含起止字节、x、advance、基线），字形只存相对 cluster 的偏移 `dx/dy`。光标位置只能是 cluster 起点，命中与绘制因此天然一致；连字和组合字符不会被拆开。
- **命中**：`hitTest` 先按 `y / lineHeight` 选行，再在行内按 cluster 的 x 区间找最近边界，返回 `(cluster 起点字节, trailing)`；`caretRect(offset, trailing)` 用同一套 cluster 边界求 x，所以 `hitTest(caretRect(o).x)` 一定回到 `o`。
- **装饰线**：`underlinePosition/underlineThickness` 取 `post`/`OS/2` 度量（`FontFace::decorationMetrics`），删除线默认落在 x-height 中线，上划线默认贴行框顶；厚度下限是 1 设备像素（`1 / dpiScale` DIP），所以细线在高 DPI 下不会消失。
- **缓存**：键 = `TextStyle::key()`（含 Font 键、行高、对齐/换行/裁剪、最大行数、字距、每条装饰线的线型/厚度/偏移/画刷哈希）+ 文本 + `maxWidth` + `dpiScale`；LRU 上限 2048 条，`detail::layoutCacheStats()/clearLayoutCache()/setLayoutCacheCapacity()` 供测试与诊断使用。容量按"一次缩放要让十几个文本块同时换宽度"取，命中率比内存更重要。
- **构建成本**（release，实测）：一段中英混排文本在**新宽度**下重建一份布局约 30 µs。`LayoutData` 只提供带参构造函数——默认构造会走 `TextStyle` 的默认成员（`Font::systemUI(14)`），等于每次布局白解析一次系统 UI 字体。
- **不可变**：`TextLayout` 是共享载荷的值类型，`create()` 命中的是同一份 `LayoutData`，布局 worker 与 UI 线程可同时读取（已有并发读取测试）。
- 未做：双向算法（当前按逻辑顺序绘制，RTL 文本顺序错误）、字素簇级光标（UAX #29）、两端对齐的 CJK 字间距、装饰线的虚线与 `skipInk`。

### 6.2 断行

- 实现 UAX #14 子集：空格、连字符、CJK 表意字符、标点禁则、组合字符不拆。
- 支持 `WrapWholeWords`（不拆词）与 `Wrap`（允许 CJK/长词按字符断行）。
- 行高：`max(fontLineHeight, lineHeight * fontSize)`；首行/末行可单独配置（后续）。
- 制表符按 4 空格宽度；连续空格保留（等宽场景）。
- 省略号：按字符/词裁剪，预留省略号宽度；与 `maxLines` 协同。
- 两端对齐（Justify）：调整空格与字符间距；CJK 可调整字间距（后续）。

#### 6.2.1 当前实现范围（M2-S2.4，`src/text/line_breaker.cpp`）

- 断行在 **cluster 列表**上做，纯函数 `breakLines(clusters, maxWidth, wrapping)` 不依赖字体，因此规则可以单独测（`[layout][breaker]`）。
- 机会点（`isBreakOpportunity`）：空格之后、连字符（`-`、`‐`、`‒`、`–`、`—`、软连字符）之后、宽字符（CJK/假名/谚文/全角）两侧；禁止出现在组合记号/变体选择符/ZWJ/emoji 肤色修饰符之前，也禁止出现在收尾标点之前或起始括号之后（`（「【` 等与 `）」】、。，！？` 等）。
- 贪心填充：溢出时回到本行最后一个机会点；`Wrap` 在没有机会点时按字符断行（长词/长 CJK 串），`WrapWholeWords` 则让该词溢出。行尾空格悬挂：留在行内但不计入 `line.width`，也不再参与对齐。
- 强制换行：`\n`、`\r`、`\r\n`（只算一次）、U+2028、U+2029；连续换行会保留空行（`lineCount` 与 `height` 都算）。
- 行高统一由所有用到的字体决定：`ascent = max(face ascender)`、`descent = max(face descender)`，`lineHeight = max(ascent + descent + lineGap, style.lineHeight * fontSize)`，`fixedLineHeight > 0` 时改用它但不小于 `ascent + descent`；半行距（half leading）分在上下，`baseline = (lineHeight - (ascent+descent)) / 2 + ascent`。
- 省略号：`maxLines` 截断或最后一行溢出且 `trimming != None` 时才触发；用最后一个保留 cluster 的字体整形 `…`，按"保留宽度 + 省略号宽度 ≤ maxWidth"退字，`WordEllipsis` 再退到最近的空格边界。省略号 cluster 的字节范围是零宽（不改变文本偏移）。
- 未做：制表符按 4 空格展开（当前按字体给的 advance）、`Justify` 的 CJK 字间距（只拉伸空格）、按词/行的省略号压缩预留（当前按字符退字）。

### 6.3 度量

- 基线、ascent/descent、行间距、首行偏移。
- 字形级 bearing/advance 来自 FreeType/HarfBuzz；布局使用整形结果，不重复测量。
- 文本控件参与父布局的 `Measure`：返回 `min(maxWidth, 内容宽)` 与行高总和。
- 缓存：相同（文本、样式、宽度、DPI、语言）命中 `TextLayout` 缓存。

#### 6.3.1 当前实现范围（M2-S2.4，`src/text/text_metrics.cpp`）

- `lineMetrics(faces, style, dpiScale)` 产出一份**整个布局共用**的纵向度量（见 6.2.1），所以中英混排时 Latin 行与 CJK 行的基线间距一致；没有可缩放字体时退化为 0.8em/0.2em。
- `decorationRule(...)` 把一条 `TextDecoration` 换成 `(y, thickness)`：下划线默认 `baseline + underlinePosition`，删除线默认 `baseline - xHeight/2 - thickness/2`，上划线默认行框顶；显式 `offset > 0` 时改用调用方给的值。
- 语言标签与 bidi 方向未参与缓存键（都还没影响结果）。
- `width()` 采用"盒子宽"语义：给了 `maxWidth` 就是 `maxWidth`，否则是最宽一行的 `width`；单行自身的宽度在 `TextLine::width`（不含悬挂空格）。空文本、无效字体或整形失败返回空布局（`lineCount() == 0`）。

### 6.4 富文本（v2）

- `RichTextBlock` 由多个 `TextRun` 组成，每个 run 有独立 `TextStyle`。
- run 边界参与整形分段；跨 run 的连字/字距不保证。
- 内联对象（图标、按钮）作为占位 run，参与行布局。

---

## 7. 命中、光标与选择

- **命中**：点 → 行 → 字形簇 → 字节偏移；返回 `before/after` affinity。
- **光标**：按字节偏移（或字素簇）计算矩形；双向文本按视觉顺序移动。
- **选择**：起止字节偏移 → 多个矩形（跨行）；高亮作为形状绘制在文本下方。
- **字素簇**：使用 UAX #29 扩展字素簇边界，避免光标落在组合字符中间。
- **整词/整行选择**：按 UAX #29 词边界；双击/三击手势由控件层提供。
- **文本内的 SDF 命中**：不做逐像素 Alpha 命中，避免选择抖动。

当前实现（M2-S2.4）：

- 光标位置等于 `LayoutCluster` 边界，`hitTest` 返回的 `byteOffset` 一定是某个簇的起点，`trailing` 表示点在簇的右半。`caretRect(offset, trailing)` 用同一份簇边界求 x，`selectionRect` 只是每行求一次左右边界，因此选择高亮、光标与字形位置不会互相漂移。
- 行的垂直范围是 `[i * lineHeight, (i + 1) * lineHeight)`；块外点击返回最近行的最近簇并置 `inside = false`，调用方可据此决定是否结束拖选。
- 未做：字素簇边界（UAX #29 的扩展字素簇，当前依赖整形器给出的簇）、双向视觉顺序、整词/整行选择。

---

## 8. 线程模型

| 操作 | 线程 | 说明 |
| --- | --- | --- |
| 字体文件加载/解析 | IO lane | 内存映射 + FT/HB face 创建 |
| 整形 | CPU/IO lane | 结果不可变，缓存共享 |
| 光栅化/SDF 生成 | CPU worker lane | 每帧预算限制，避免卡顿 |
| 图集打包 | 渲染线程（短临界区） | 只读字形位图 |
| 布局 | 布局 worker / UI 线程 | 在 `LayoutSnapshot` 上计算；缓存命中同步；首次可同步整形 |
| 上传 | 渲染线程 | 批量拷贝 |

- `FT_Face` 非线程安全：每个线程持有独立 face 实例（共享底层 blob），或对 face 加锁；优先独立实例。
- `hb_font_t` 只读使用可共享；`hb_buffer_t` 每次新建。
- 缓存使用分片锁或读写锁；整形结果不可变，读路径无锁。
- 首帧预热的字形集合可由主题/字体配置提供。

---

## 9. 性能预算

- 整形缓存命中率 > 95%（常规 UI）。
- 每帧光栅化预算：2 ms（4K/120Hz 场景）；超出则推迟非可见字形。
- 字形图集上传：每帧 ≤ 4 MB。
- 10,000 字形布局 + 绘制：CPU ≤ 1.5 ms，GPU 合批 ≤ 2 draw。
- 文本布局缓存命中：同一文本/宽度重复测量 ≤ 50 µs。

---

## 10. 授权与合规

- 不随框架分发任何商业字体。
- 示例与测试仅使用 SIL OFL/Apache 等开放许可字体，并保留许可证文件。
- 系统字体通过平台 API 枚举，不复制字体文件。
- 用户字体由应用负责授权；框架仅读取。

---

## 11. 源码引入与裁剪

```text
third_party/freetype/    固定版本源码（2.13.3）
third_party/harfbuzz/    固定版本源码（8.5.0）
```

FreeType 模块裁剪（`third_party/freetype/jewel/ftmodule.h` 自定义，细节见分册 07 §4.2）：

- 保留：`truetype`、`cff`（含 CFF2）、`sfnt`、`autofit`、`psaux`/`pshinter`/`psnames`、`smooth`、`sdf` + `bsdf`（SDF 光栅器）。
- 关闭：Type1、CID、PFR、Type 42、Windows FNT、PCF、BDF、`raster1` 单色光栅器。
- `src/gzip`（自带 zlib 子集）必须编译：2.13.3 默认开启 `FT_CONFIG_OPTION_USE_ZLIB`，`sfnt.c` 引用 `FT_Gzip_Uncompress`；bzip2/libpng/brotli 集成保持关闭，因此整库无外部依赖。
- SVG-in-OpenType 的解析器随 `sfnt.c` 编入（上游默认 `FT_CONFIG_OPTION_SVG`），但不注册 SVG 渲染器。

HarfBuzz 裁剪（`cmake/HarfBuzz.cmake`，unity 单元 `src/harfbuzz.cc`）：

- 保留 OpenType shaper 与全部复杂脚本 shaper，保留可变字体与 OT 特性。
- 关闭 AAT、Graphite、Uniscribe、DirectWrite、GDI、CoreText shaper，以及 `HB_NO_GETENV`/`HB_NO_ATEXIT`（不受环境变量与退出钩子影响）。
- **保留 FreeType 集成**（`HAVE_FREETYPE`，即 hb-ft）：整形以 `FT_Face` 为输入，字体栈只有一份，度量与 kerning 与光栅化一致；缺这个宏时符号不存在，整形会静默退回内置 font funcs。
- subset/draw 不在 unity 单元里，天然缺席；GLib/GObject/ICU 上游即为可选。

编译与链接（细节见分册 07 §4.4）：

- 静态库；第三方目标以 `/W0` 编译、不接 `/W4 /WX`、不参与 LTO；最终链接仍有 `/OPT:REF /OPT:ICF`。
- 裁剪验证：`dumpbin /symbols jewel_freetype.lib` / `jewel_harfbuzz.lib` 符号扫描，加上运行期 `FT_Get_Module` / `hb_shape_list_shapers()` 断言（`tests/unit/text/library_tests.cpp`）。

---

## 12. 验证标准

- [ ] 中英混排、CJK、阿拉伯语、天城文、泰文整形正确（与 HarfBuzz 参考输出对比）。
- [ ] 用户可设置首选字族与有序回退链；拉丁 + CJK + emoji 混排按 run 回退，基线稳定。
- [ ] 字重/字宽/斜体缺失时按最近匹配或合成，不中断回退链。
- [ ] 缺字显示 tofu 并输出诊断；回退缓存命中率符合预算。
- [ ] 下划线/上划线/删除线可多条共存，支持独立画刷、厚度、偏移与虚线。
- [ ] 双向文本光标移动与选择符合视觉顺序。
- [ ] 字体回退按 run 生效，基线不跳动。
- [ ] 16px–512px 文本在 100%–200% DPI 下清晰，无可见 hinting 抖动。
- [ ] 10,000 字形场景达到性能预算。
- [ ] 灰度与 SDF 模式切换无布局差异（仅视觉边缘差异）。
- [ ] 彩色 emoji 正确显示，不破坏合批。
- [ ] 字形图集 LRU 在压力下不泄漏、不越界。
- [ ] 字体加载失败返回明确错误，UI 回退到系统字体。

已达成（M2-S2.2，`ctest` 组 `text.font` 与 `text.fallback`，共 23 个用例）：

- [x] 系统字体按名称/别名查族，大小写不敏感且解析到同一身份；未知族返回 `NotFound`。
- [x] 字体文件加载：读族名、报告 `IoError`（文件不存在）与 `ParseError`（不是字体）。
- [x] 泛型族回退到平台默认，且不同类别身份不同；`systemUI()` 总能给出有效族。
- [x] `Font` 值语义：派生不改原值、等值即等哈希、`withSize(<=0)` 与无效值传播为无效。
- [x] 族链顺序：追加/替换首选/替换回退链的语义符合 §3.1。
- [x] 加载缓存线程安全：同一文件在多线程下得到同一个 `FT_Face`。
- [x] 缺字上报：`missingGlyphs()` 返回码点与脚本，私有区码点稳定触发 tofu。
- [x] 回退 run 切分：单一族一段、脚本边界切段、显式回退先于全局链、最后手段链兜底。
- [x] 合成判定与策略否决；emoji 组优先 color face；诊断模式只用一个 run。

已达成（M2-S2.3，`ctest` 组 `text.shaping`、`text.rasterizer`、`golden.text`）：

- [x] Latin/CJK 整形位置正确，簇保持 UTF-8 字节偏移（见 §4.2.1）。
- [x] 小字号灰度清晰；SDF 字形在缩放/旋转下与灰度覆盖同一包围盒（golden `text_sdf`）。
- [x] 10,000 字形混两种图集格式仍只有 2 个 draw（`render.scenebuilder`）。
- [x] 灰度与 SDF 模式切换无布局差异（两者共享同一份布局与几何）。

已达成（M2-S2.4，`ctest` 组 `text.layout` 与 `golden.text`，共 22 个用例）：

- [x] 中英混排宽度/行高正确：所有字体共用一份纵向度量，CJK 全角字符占一个 em，混排行共用基线。
- [x] 装饰线在缩放/DPI 下位置正确：`golden.text` 的 `text_underline_dpi1/dpi2` 用例比较了同一条下划线在 1x/2x 下的行位置与覆盖面积（面积比 4:1）。
- [x] 文本布局缓存命中：同文本/样式/宽度/DPI 第二次调用命中缓存并返回同一载荷（`hash()` 相同）。
- [x] 布局 worker 可读取不可变 `TextLayout`：四个线程并发读取度量、命中与光标结果与主线程一致。
- [x] 文本命中与绘制一致：`hitTest` 与 `caretRect` 都走 cluster 边界，反向验证每个簇的起点能把自己命中回来。
- [ ] 双向文本与字素簇级光标（S2.4 未做，见 §6.1.1）；装饰线虚线/`skipInk` 未接线。
