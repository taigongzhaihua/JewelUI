// TextLayout: itemization, shaping, line breaking, positioning, hit testing and
// decoration placement, plus the layout cache every create() goes through.

#include <jewel/core/log.hpp>
#include <jewel/text/text_layout.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>

#include "text/fallback.hpp"
#include "text/font_face.hpp"
#include "text/font_manager.hpp"
#include "text/line_breaker.hpp"
#include "text/shaper.hpp"
#include "text/text_layout_cache.hpp"
#include "text/text_layout_data.hpp"
#include "text/text_metrics.hpp"

namespace jewel {

namespace {

void appendFloat(std::string& target, float value) {
    char buffer[32] = {};
    const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer) - 1, value);
    if (result.ec == std::errc{}) {
        target.append(buffer, result.ptr);
    } else {
        target.append("0");
    }
}

void appendUnsigned(std::string& target, std::uint64_t value) {
    char buffer[24] = {};
    const std::to_chars_result result = std::to_chars(buffer, buffer + sizeof(buffer) - 1, value);
    if (result.ec == std::errc{}) {
        target.append(buffer, result.ptr);
    } else {
        target.append("0");
    }
}

// 布局缓存。键为完整样式键加文本、换行宽度与 DPI 缩放；按最近最少使用逐出。
class LayoutCache {
public:
    std::shared_ptr<const detail::LayoutData> find(const std::string& key) {
        const std::lock_guard lock(mutex_);
        const auto found = entries_.find(key);
        if (found == entries_.end()) {
            ++misses_;
            return nullptr;
        }
        found->second.stamp = ++clock_;
        ++hits_;
        return found->second.data;
    }

    void store(const std::string& key, std::shared_ptr<const detail::LayoutData> data) {
        const std::lock_guard lock(mutex_);
        Entry& entry = entries_[key];
        entry.data = std::move(data);
        entry.stamp = ++clock_;
        while (entries_.size() > capacity_) {
            evictOldest();
        }
    }

    detail::LayoutCacheStats stats() const {
        const std::lock_guard lock(mutex_);
        detail::LayoutCacheStats stats;
        stats.hits = hits_;
        stats.misses = misses_;
        stats.entries = entries_.size();
        stats.capacity = capacity_;
        return stats;
    }

    void clear() {
        const std::lock_guard lock(mutex_);
        entries_.clear();
        hits_ = 0;
        misses_ = 0;
    }

    void setCapacity(std::size_t capacity) {
        const std::lock_guard lock(mutex_);
        capacity_ = std::max<std::size_t>(capacity, 1u);
        while (entries_.size() > capacity_) {
            evictOldest();
        }
    }

private:
    struct Entry {
        std::shared_ptr<const detail::LayoutData> data;
        std::uint64_t stamp = 0;
    };

    // 调用方持锁。缓存很小，线性扫描最旧时间戳比维护侵入式链表更便宜。
    void evictOldest() {
        auto oldest = entries_.end();
        for (auto entry = entries_.begin(); entry != entries_.end(); ++entry) {
            if (oldest == entries_.end() || entry->second.stamp < oldest->second.stamp) {
                oldest = entry;
            }
        }
        if (oldest != entries_.end()) {
            entries_.erase(oldest);
        }
    }

    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> entries_;
    std::uint64_t clock_ = 0;
    std::uint64_t hits_ = 0;
    std::uint64_t misses_ = 0;
    // 缩放时同一段文本会以大量不同宽度反复出现：容量太小会把它自己的条目挤掉，
    // 每次拖动都退化成重新断行。一页界面几十个文本块 × 几十个宽度，2048 覆盖一次
    // 来回拖动绰绰有余（实测布局从 11 ms 降到 6.7 ms），内存按每项 2–3 KB 计在
    // 6 MB 以内。
    std::size_t capacity_ = 2048;
};

LayoutCache& layoutCache() {
    static LayoutCache cache;
    return cache;
}

// 宽度无关的整形结果：itemize、HarfBuzz 整形与字簇构建只依赖文本、样式与 DPI。
//
// 换行宽度变了只需要在它之上重新断行与定位，因此这两段分开缓存：拖动窗口时每个
// 文本块都会拿到新的可用宽度，缓存命中的正是最贵的那一段。
struct ShapePlan {
    std::vector<detail::LayoutGlyph> glyphs;    // 按字簇顺序排列的字形
    std::vector<detail::LayoutCluster> clusters;
    std::vector<detail::BreakCluster> breaks;   // 供 `breakLines()` 使用的字簇摘要
    detail::LineMetrics lineMetrics;
};

// 整形缓存。键为样式键加文本与 DPI 缩放，**不含换行宽度**。
class ShapePlanCache {
public:
    std::shared_ptr<const ShapePlan> find(const std::string& key) {
        const std::lock_guard lock(mutex_);
        const auto found = entries_.find(key);
        if (found == entries_.end()) {
            return nullptr;
        }
        found->second.stamp = ++clock_;
        return found->second.plan;
    }

    void store(const std::string& key, std::shared_ptr<const ShapePlan> plan) {
        const std::lock_guard lock(mutex_);
        Entry& entry = entries_[key];
        entry.plan = std::move(plan);
        entry.stamp = ++clock_;
        while (entries_.size() > capacity_) {
            evictOldest();
        }
    }

    void setCapacity(std::size_t capacity) {
        const std::lock_guard lock(mutex_);
        capacity_ = std::max<std::size_t>(capacity, 1u);
        while (entries_.size() > capacity_) {
            evictOldest();
        }
    }

private:
    struct Entry {
        std::shared_ptr<const ShapePlan> plan;
        std::uint64_t stamp = 0;
    };

    // 调用方持锁。缓存很小，线性扫描最旧时间戳比维护侵入式链表更便宜。
    void evictOldest() {
        auto oldest = entries_.end();
        for (auto entry = entries_.begin(); entry != entries_.end(); ++entry) {
            if (oldest == entries_.end() || entry->second.stamp < oldest->second.stamp) {
                oldest = entry;
            }
        }
        if (oldest != entries_.end()) {
            entries_.erase(oldest);
        }
    }

    mutable std::mutex mutex_;
    std::unordered_map<std::string, Entry> entries_;
    std::uint64_t clock_ = 0;
    std::size_t capacity_ = 256;
};

ShapePlanCache& shapePlanCache() {
    static ShapePlanCache cache;
    return cache;
}

// 整个进程共用一个整形器：其 HarfBuzz 字体按字面与尺寸缓存，所有入口已在
// 共享字面互斥量下运行。
detail::Shaper& sharedShaper() {
    static detail::Shaper shaper;
    return shaper;
}

// itemized 文本中的一个已整形 run。
struct ShapedRunPlan {
    std::shared_ptr<detail::FontFace> face;
    detail::ShapedRun shaped;
    std::size_t begin = 0;
    std::size_t end = 0;
};

// 最后保留的行在省略号之前能容纳多少个字簇。
struct TrimPlan {
    std::size_t clusterCount = 0;
    bool appendEllipsis = false;
};

constexpr const char* kEllipsisUtf8 = "\xE2\x80\xA6";

std::size_t clampOffset(std::size_t offset, std::size_t size) noexcept {
    return std::min(offset, size);
}

} // namespace

std::string TextStyle::key() const {
    std::string key(font.key());
    key.append("|lh=");
    appendFloat(key, lineHeight);
    key.append("|flh=");
    appendFloat(key, fixedLineHeight);
    key.append("|al=");
    appendUnsigned(key, static_cast<std::uint64_t>(alignment));
    key.append("|wr=");
    appendUnsigned(key, static_cast<std::uint64_t>(wrapping));
    key.append("|tr=");
    appendUnsigned(key, static_cast<std::uint64_t>(trimming));
    key.append("|ml=");
    appendUnsigned(key, maxLines);
    key.append("|ls=");
    appendFloat(key, letterSpacing);
    key.append("|ws=");
    appendFloat(key, wordSpacing);
    for (const TextDecoration& decoration : decorations) {
        key.append("|d=");
        appendUnsigned(key, static_cast<std::uint64_t>(decoration.line));
        key.push_back(':');
        appendFloat(key, decoration.thickness);
        key.push_back(':');
        appendFloat(key, decoration.offset);
        key.push_back(':');
        appendUnsigned(key, decoration.brush.hash());
        key.push_back(':');
        appendUnsigned(key, decoration.dash.pattern.size());
        for (const float dash : decoration.dash.pattern) {
            appendFloat(key, dash);
            key.push_back(',');
        }
        appendFloat(key, decoration.dash.offset);
        key.append(decoration.skipInk ? ":ink" : ":solid");
    }
    return key;
}

namespace {

// 只做与宽度无关的部分：itemize、整形、字簇与断行摘要。命中缓存时这一整段都不执行。
std::shared_ptr<const ShapePlan> buildShapePlan(std::string_view text,
                                                const TextStyle& style,
                                                float scale) {
    detail::TextEngine& engine = detail::TextEngine::instance();
    const detail::ItemizeResult itemized =
        detail::itemizeText(text, style.font, engine, engine.itemizeOptions());

    std::vector<ShapedRunPlan> plans;
    std::vector<std::shared_ptr<detail::FontFace>> faces;
    plans.reserve(itemized.runs.size());
    for (const detail::TextRun& run : itemized.runs) {
        if (run.end <= run.begin) {
            continue;
        }
        std::shared_ptr<detail::FontFace> face = detail::openFace(run.family, style.font);
        if (face == nullptr) {
            continue;
        }
        const std::string_view runText = text.substr(run.begin, run.end - run.begin);
        Result<detail::ShapedRun> shaped =
            sharedShaper().shape(face, style.font, runText, run.script);
        if (!shaped) {
            log(LogLevel::Warning,
                std::string("text layout could not shape a run: ") + shaped.error().message);
            continue;
        }
        faces.push_back(face);
        plans.push_back(
            ShapedRunPlan{std::move(face), std::move(shaped).value(), run.begin, run.end});
    }
    if (plans.empty()) {
        return nullptr;
    }

    const std::vector<detail::DecodedCodepoint> codepoints = detail::decodeUtf8(text);
    const detail::LineMetrics lineMetrics = detail::lineMetrics(faces, style, scale);

    auto plan = std::make_shared<ShapePlan>();
    plan->lineMetrics = lineMetrics;

    std::size_t codepointIndex = 0;
    for (const ShapedRunPlan& shapedPlan : plans) {
        const std::vector<detail::ShapedGlyph>& glyphs = shapedPlan.shaped.glyphs;
        std::size_t index = 0;
        bool previousWasCr = false;
        while (index < glyphs.size()) {
            std::size_t glyphEnd = index + 1;
            while (glyphEnd < glyphs.size() && glyphs[glyphEnd].cluster == glyphs[index].cluster) {
                ++glyphEnd;
            }
            const auto beginByte =
                static_cast<std::uint32_t>(shapedPlan.begin + glyphs[index].cluster);
            const auto endByte = static_cast<std::uint32_t>(
                glyphEnd < glyphs.size() ? shapedPlan.begin + glyphs[glyphEnd].cluster
                                         : shapedPlan.end);

            // Codepoints covered by this cluster, for the breaking rules.
            while (codepointIndex < codepoints.size() &&
                   codepoints[codepointIndex].end <= beginByte) {
                ++codepointIndex;
            }
            const std::size_t firstCodepointIndex = codepointIndex;
            std::size_t lastCodepointIndex = firstCodepointIndex;
            while (lastCodepointIndex < codepoints.size() &&
                   codepoints[lastCodepointIndex].end <= endByte) {
                ++lastCodepointIndex;
            }
            char32_t firstCodepoint = 0;
            char32_t lastCodepoint = 0;
            if (firstCodepointIndex < codepoints.size()) {
                firstCodepoint = codepoints[firstCodepointIndex].value;
            }
            if (lastCodepointIndex > firstCodepointIndex) {
                lastCodepoint = codepoints[lastCodepointIndex - 1].value;
            } else {
                lastCodepoint = firstCodepoint;
            }
            codepointIndex = lastCodepointIndex;

            bool mandatoryBreak = false;
            for (std::size_t cp = firstCodepointIndex; cp < lastCodepointIndex; ++cp) {
                mandatoryBreak = mandatoryBreak || detail::isLineTerminator(codepoints[cp].value);
            }
            // CrLf is one line break, not two: the Lf cluster that follows a Cr is
            // dropped so no empty line appears between them.
            if (mandatoryBreak && firstCodepoint == U'\n' && previousWasCr) {
                previousWasCr = false;
                index = glyphEnd;
                continue;
            }
            previousWasCr = mandatoryBreak && lastCodepoint == U'\r';

            detail::LayoutCluster cluster;
            cluster.beginByte = beginByte;
            cluster.endByte = endByte;
            cluster.firstGlyph = static_cast<std::uint32_t>(plan->glyphs.size());
            cluster.isSpace = detail::isBreakableSpace(lastCodepoint) && !mandatoryBreak;

            float advanceInCluster = 0.0f;
            // Keep the break cluster for layout, but never paint its missing-glyph box.
            for (std::size_t glyph = index; !mandatoryBreak && glyph < glyphEnd; ++glyph) {
                detail::LayoutGlyph record;
                record.face = shapedPlan.face;
                record.glyphId = glyphs[glyph].glyphId;
                record.clusterIndex = static_cast<std::uint32_t>(plan->clusters.size());
                record.dx = advanceInCluster + glyphs[glyph].xOffset;
                record.dy = glyphs[glyph].yOffset;
                plan->glyphs.push_back(std::move(record));
                advanceInCluster += glyphs[glyph].xAdvance;
                ++cluster.glyphCount;
            }

            float advance = advanceInCluster;
            if (!mandatoryBreak) {
                advance += style.letterSpacing;
                if (cluster.isSpace) {
                    advance += style.wordSpacing;
                }
            }
            cluster.advance = std::max(advance, 0.0f);
            plan->clusters.push_back(cluster);

            detail::BreakCluster breakCluster;
            breakCluster.beginByte = beginByte;
            breakCluster.endByte = endByte;
            breakCluster.advance = cluster.advance;
            breakCluster.firstCodepoint = firstCodepoint;
            breakCluster.lastCodepoint = lastCodepoint;
            breakCluster.isSpace = cluster.isSpace;
            breakCluster.isMandatoryBreak = mandatoryBreak;
            plan->breaks.push_back(breakCluster);

            index = glyphEnd;
        }
    }

    if (plan->clusters.empty()) {
        return nullptr;
    }
    return plan;
}

// 取得（或构建）某个文本在当前样式与 DPI 下的整形结果。
std::shared_ptr<const ShapePlan> shapePlanFor(std::string_view text,
                                              const TextStyle& style,
                                              float scale) {
    std::string key = style.key();
    key.push_back('\x1f');
    key.append(text);
    key.push_back('@');
    appendFloat(key, scale);

    if (std::shared_ptr<const ShapePlan> cached = shapePlanCache().find(key)) {
        return cached;
    }
    std::shared_ptr<const ShapePlan> plan = buildShapePlan(text, style, scale);
    if (plan != nullptr) {
        shapePlanCache().store(key, plan);
    }
    return plan;
}

// 构建载荷；保存 `keyHash`，使调用方可以低成本比较布局。
//
// 只有断行、截断与定位依赖 `maxWidth`：整形与字簇从缓存里取，因此可用宽度变化时
// 不会重新整形。
std::shared_ptr<const detail::LayoutData> buildLayout(std::string_view text,
                                                      const TextStyle& style,
                                                      float maxWidth,
                                                      float dpiScale,
                                                      std::size_t keyHash) {
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    const float fontSize = style.font.size();
    if (text.empty() || !style.font.isValid() || !(fontSize > 0.0f)) {
        return nullptr;
    }

    const std::shared_ptr<const ShapePlan> plan = shapePlanFor(text, style, scale);
    if (plan == nullptr) {
        return nullptr;
    }

    auto data = std::make_shared<detail::LayoutData>(std::string(text), style, maxWidth, scale,
                                                    keyHash);
    // 截断会裁掉尾部，因此这里的字形与字簇必须是副本而不是共享的。
    data->glyphs = plan->glyphs;
    data->clusters = plan->clusters;
    const detail::LineMetrics lineMetrics = plan->lineMetrics;

    std::vector<detail::BreakLine> brokenLines =
        detail::breakLines(plan->breaks, maxWidth, style.wrapping);

    // Truncation: drop the lines past maxLines, then fit the ellipsis in the last
    // kept line.
    const bool limited = style.maxLines > 0 && brokenLines.size() > style.maxLines;
    if (limited) {
        brokenLines.resize(style.maxLines);
    }
    const bool wantsTrimming = style.trimming != TextTrimming::None && maxWidth > 0.0f &&
                               (limited || brokenLines.back().advance > maxWidth);
    TrimPlan trim;
    // Keep the last kept line whole unless trimming shrinks it.
    trim.clusterCount = brokenLines.back().lastCluster - brokenLines.back().firstCluster;
    if (wantsTrimming) {
        const detail::BreakLine& last = brokenLines.back();
        // Width of the kept clusters of the last line, minus what has to be reserved
        // for the ellipsis.
        float ellipsisWidth = 0.0f;
        std::shared_ptr<detail::FontFace> lastFace;
        if (last.lastCluster > last.firstCluster) {
            const detail::LayoutCluster& tail = data->clusters[last.lastCluster - 1];
            if (tail.glyphCount > 0) {
                lastFace = data->glyphs[tail.firstGlyph].face;
            }
        }
        if (lastFace != nullptr) {
            Result<detail::ShapedRun> shapedEllipsis =
                sharedShaper().shape(lastFace, style.font, kEllipsisUtf8);
            if (shapedEllipsis) {
                ellipsisWidth = shapedEllipsis.value().advanceX;
                trim.appendEllipsis = true;
            } else {
                log(LogLevel::Warning,
                    std::string("text layout could not shape the ellipsis: ") +
                        shapedEllipsis.error().message);
            }
        }

        if (trim.appendEllipsis) {
            std::size_t keep = last.lastCluster;
            float width = 0.0f;
            for (std::size_t cluster = last.firstCluster; cluster < last.lastCluster; ++cluster) {
                width += data->clusters[cluster].advance;
            }
            while (keep > last.firstCluster && width + ellipsisWidth > maxWidth) {
                --keep;
                width -= data->clusters[keep].advance;
            }
            if (style.trimming == TextTrimming::WordEllipsis && keep > last.firstCluster) {
                std::size_t wordEnd = keep;
                while (wordEnd > last.firstCluster && !data->clusters[wordEnd - 1].isSpace) {
                    --wordEnd;
                }
                if (wordEnd > last.firstCluster) {
                    keep = wordEnd;
                }
            }
            trim.clusterCount = keep - last.firstCluster;
        }
    }

    // Apply the truncation: keep a prefix of the clusters and glyphs, and give the
    // last line its new cluster count.
    const std::uint32_t keepClusters =
        static_cast<std::uint32_t>(brokenLines.back().firstCluster + trim.clusterCount);
    if (keepClusters < data->clusters.size()) {
        const std::uint32_t keepGlyphs =
            data->clusters[keepClusters].firstGlyph; // glyphs are stored in cluster order
        data->clusters.resize(keepClusters);
        data->glyphs.resize(keepGlyphs);
    }
    brokenLines.back().lastCluster = keepClusters;

    if (trim.appendEllipsis) {
        const detail::BreakLine& last = brokenLines.back();
        std::shared_ptr<detail::FontFace> face;
        if (last.lastCluster > last.firstCluster) {
            const detail::LayoutCluster& tail = data->clusters[last.lastCluster - 1];
            if (tail.glyphCount > 0) {
                face = data->glyphs[tail.firstGlyph].face;
            }
        }
        if (face != nullptr) {
            Result<detail::ShapedRun> shapedEllipsis =
                sharedShaper().shape(face, style.font, kEllipsisUtf8);
            if (shapedEllipsis) {
                const std::uint32_t byteOffset =
                    last.lastCluster > 0 ? data->clusters[last.lastCluster - 1].endByte : 0;
                detail::LayoutCluster cluster;
                cluster.beginByte = byteOffset;
                cluster.endByte = byteOffset;
                cluster.firstGlyph = static_cast<std::uint32_t>(data->glyphs.size());
                float advance = 0.0f;
                for (const detail::ShapedGlyph& glyph : shapedEllipsis.value().glyphs) {
                    detail::LayoutGlyph record;
                    record.face = face;
                    record.glyphId = glyph.glyphId;
                    record.clusterIndex = static_cast<std::uint32_t>(data->clusters.size());
                    record.dx = advance + glyph.xOffset;
                    record.dy = glyph.yOffset;
                    data->glyphs.push_back(std::move(record));
                    advance += glyph.xAdvance;
                    ++cluster.glyphCount;
                }
                cluster.advance = advance;
                data->clusters.push_back(cluster);
                brokenLines.back().lastCluster = static_cast<std::uint32_t>(data->clusters.size());
            }
        }
    }

    // Positioning: one pass over the lines, then one over their clusters.
    float widestLine = 0.0f;
    for (const detail::BreakLine& line : brokenLines) {
        widestLine = std::max(widestLine, line.advance);
    }
    const float boxWidth = maxWidth > 0.0f ? std::max(maxWidth, 0.0f) : widestLine;

    data->metrics.ascent = lineMetrics.ascent;
    data->metrics.descent = lineMetrics.descent;
    data->metrics.lineHeight = lineMetrics.lineHeight;
    data->metrics.baseline = lineMetrics.baseline;
    data->metrics.width = boxWidth;
    data->metrics.height = lineMetrics.lineHeight * static_cast<float>(brokenLines.size());

    data->lines.reserve(brokenLines.size());
    data->lineRanges.reserve(brokenLines.size());
    for (std::size_t lineIndex = 0; lineIndex < brokenLines.size(); ++lineIndex) {
        detail::BreakLine& line = brokenLines[lineIndex];
        const float top = lineMetrics.lineHeight * static_cast<float>(lineIndex);
        const float baseline = top + lineMetrics.baseline;

        float lineWidth = line.advance;
        float x = 0.0f;
        float justifyExtra = 0.0f;
        const bool lastLine = lineIndex + 1 == brokenLines.size();
        switch (style.alignment) {
        case TextAlignment::Start:
            break;
        case TextAlignment::Center:
            x = (boxWidth - lineWidth) * 0.5f;
            break;
        case TextAlignment::End:
            x = boxWidth - lineWidth;
            break;
        case TextAlignment::Justify:
            if (!lastLine && lineWidth < boxWidth) {
                std::size_t spaces = 0;
                for (std::uint32_t cluster = line.firstCluster; cluster < line.lastCluster;
                     ++cluster) {
                    spaces += data->clusters[cluster].isSpace ? 1u : 0u;
                }
                if (spaces > 0) {
                    justifyExtra = (boxWidth - lineWidth) / static_cast<float>(spaces);
                    lineWidth = boxWidth;
                }
            }
            break;
        }

        TextLine publicLine;
        publicLine.beginByte =
            line.firstCluster < line.lastCluster
                ? data->clusters[line.firstCluster].beginByte
                : (line.firstCluster > 0 ? data->clusters[line.firstCluster - 1].endByte : 0);
        publicLine.endByte = line.firstCluster < line.lastCluster
                                 ? data->clusters[line.lastCluster - 1].endByte
                                 : publicLine.beginByte;
        publicLine.bounds = Rect{x, top, std::max(lineWidth, 0.0f), lineMetrics.lineHeight};
        publicLine.baseline = baseline;
        publicLine.width = std::max(lineWidth, 0.0f);

        for (std::uint32_t cluster = line.firstCluster; cluster < line.lastCluster; ++cluster) {
            detail::LayoutCluster& record = data->clusters[cluster];
            record.x = x;
            record.baseline = baseline;
            if (justifyExtra > 0.0f && record.isSpace) {
                record.advance += justifyExtra;
            }
            x += record.advance;
        }

        data->lines.push_back(publicLine);
        data->lineRanges.push_back(
            detail::LayoutLineRange{line.firstCluster, line.lastCluster - line.firstCluster});
    }

    // Decorations: one rule per line per decoration, skipping empty lines.
    if (!style.decorations.empty()) {
        const float pixelSize = fontSize * scale;
        for (std::size_t lineIndex = 0; lineIndex < data->lines.size(); ++lineIndex) {
            const TextLine& line = data->lines[lineIndex];
            if (!(line.width > 0.0f)) {
                continue;
            }
            const detail::LayoutLineRange& range = data->lineRanges[lineIndex];
            std::shared_ptr<detail::FontFace> face;
            if (range.clusterCount > 0) {
                const detail::LayoutCluster& first = data->clusters[range.firstCluster];
                if (first.glyphCount > 0) {
                    face = data->glyphs[first.firstGlyph].face;
                }
            }
            if (face == nullptr) {
                continue;
            }
            for (std::size_t decorationIndex = 0; decorationIndex < style.decorations.size();
                 ++decorationIndex) {
                const TextDecoration& decoration = style.decorations[decorationIndex];
                const detail::DecorationRule rule = detail::decorationRule(
                    decoration, *face, pixelSize, scale, line.bounds.y, line.baseline);
                TextDecorationRect rect;
                rect.bounds = Rect{line.bounds.x, rule.y, line.width, rule.thickness};
                rect.line = decoration.line;
                rect.decoration = decorationIndex;
                data->decorations.push_back(rect);
            }
        }
    }

    return data;
}

// 字节偏移在 `line` 内的插入符 x 坐标；参见 TextLayout::caretRect。
float caretX(const detail::LayoutData& data,
             const TextLine& line,
             const detail::LayoutLineRange& range,
             std::size_t offset,
             bool trailing) {
    const detail::LayoutCluster* clusters = data.clusters.data() + range.firstCluster;
    std::size_t index = 0;
    while (index < range.clusterCount && clusters[index].beginByte < offset) {
        ++index;
    }
    if (trailing && index < range.clusterCount && clusters[index].beginByte == offset) {
        ++index;
    }
    if (index < range.clusterCount) {
        return clusters[index].x;
    }
    if (range.clusterCount > 0) {
        const detail::LayoutCluster& last = clusters[range.clusterCount - 1];
        return last.x + last.advance;
    }
    return line.bounds.x;
}

} // namespace

TextLayout
TextLayout::create(std::string_view utf8, const TextStyle& style, float maxWidth, float dpiScale) {
    const float scale = dpiScale > 0.0f ? dpiScale : 1.0f;
    std::string key = style.key();
    key.push_back('\x1f');
    key.append(utf8);
    key.push_back('\x1f');
    appendFloat(key, maxWidth);
    key.push_back('@');
    appendFloat(key, scale);

    if (std::shared_ptr<const detail::LayoutData> cached = layoutCache().find(key)) {
        return detail::TextLayoutAccess::adopt(std::move(cached), style.foreground);
    }

    std::size_t hash = static_cast<std::size_t>(0xCBF29CE484222325ULL);
    for (const char character : key) {
        hash ^= static_cast<unsigned char>(character);
        hash *= static_cast<std::size_t>(0x100000001B3ULL);
    }

    std::shared_ptr<const detail::LayoutData> data =
        buildLayout(utf8, style, maxWidth, scale, hash);
    if (data == nullptr) {
        return TextLayout{};
    }
    layoutCache().store(key, data);
    return detail::TextLayoutAccess::adopt(std::move(data), style.foreground);
}

std::string_view TextLayout::text() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? std::string_view(data->text) : std::string_view{};
}

const TextStyle& TextLayout::style() const noexcept {
    static const TextStyle kEmptyStyle;
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? data->style : kEmptyStyle;
}

const Brush& TextLayout::foreground() const noexcept { return foreground_; }

float TextLayout::dpiScale() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? data->dpiScale : 1.0f;
}

float TextLayout::maxWidth() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? data->maxWidth : 0.0f;
}

TextMetrics TextLayout::metrics() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? data->metrics : TextMetrics{};
}

float TextLayout::width() const noexcept {
    return metrics().width;
}

float TextLayout::height() const noexcept {
    return metrics().height;
}

std::size_t TextLayout::lineCount() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? data->lines.size() : 0u;
}

std::span<const TextLine> TextLayout::lines() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? std::span<const TextLine>(data->lines) : std::span<const TextLine>{};
}

TextHitResult TextLayout::hitTest(Point localPoint) const {
    TextHitResult result;
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    if (data == nullptr || data->lines.empty()) {
        return result;
    }

    const float lineHeight = data->metrics.lineHeight > 0.0f ? data->metrics.lineHeight : 1.0f;
    const auto raw = static_cast<long>(std::floor(localPoint.y / lineHeight));
    const auto lineCount = static_cast<long>(data->lines.size());
    const long lineIndex = std::clamp<long>(raw, 0, lineCount - 1);
    result.inside = localPoint.y >= 0.0f && localPoint.y < data->metrics.height;

    const TextLine& line = data->lines[static_cast<std::size_t>(lineIndex)];
    const detail::LayoutLineRange& range = data->lineRanges[static_cast<std::size_t>(lineIndex)];
    if (range.clusterCount == 0) {
        result.byteOffset = line.beginByte;
        return result;
    }

    const detail::LayoutCluster* clusters = data->clusters.data() + range.firstCluster;
    for (std::uint32_t index = 0; index < range.clusterCount; ++index) {
        const detail::LayoutCluster& cluster = clusters[index];
        if (localPoint.x < cluster.x + cluster.advance) {
            result.byteOffset = cluster.beginByte;
            result.trailing = localPoint.x - cluster.x >= cluster.advance * 0.5f;
            return result;
        }
    }
    result.byteOffset = clusters[range.clusterCount - 1].beginByte;
    result.trailing = true;
    return result;
}

Rect TextLayout::caretRect(std::size_t byteOffset, bool trailing) const {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    if (data == nullptr || data->lines.empty()) {
        return Rect{};
    }
    const std::size_t offset = clampOffset(byteOffset, data->text.size());

    std::size_t lineIndex = 0;
    for (std::size_t index = 0; index < data->lines.size(); ++index) {
        if (data->lines[index].beginByte <= offset) {
            lineIndex = index;
        }
    }
    const TextLine& line = data->lines[lineIndex];
    const float x = caretX(*data, line, data->lineRanges[lineIndex], offset, trailing);
    return Rect{x, line.bounds.y, 0.0f, line.bounds.height};
}

std::vector<Rect> TextLayout::selectionRect(std::size_t startByte, std::size_t endByte) const {
    std::vector<Rect> rects;
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    if (data == nullptr || data->lines.empty()) {
        return rects;
    }
    std::size_t start = clampOffset(startByte, data->text.size());
    std::size_t end = clampOffset(endByte, data->text.size());
    if (start > end) {
        std::swap(start, end);
    }
    if (start == end) {
        return rects;
    }

    for (std::size_t index = 0; index < data->lines.size(); ++index) {
        const TextLine& line = data->lines[index];
        const std::size_t begin = std::max(start, line.beginByte);
        const std::size_t finish = std::min(end, line.endByte);
        if (begin >= finish) {
            continue;
        }
        const detail::LayoutLineRange& range = data->lineRanges[index];
        const float left = caretX(*data, line, range, begin, false);
        const float right = caretX(*data, line, range, finish, false);
        rects.push_back(
            Rect{std::min(left, right), line.bounds.y, std::abs(right - left), line.bounds.height});
    }
    return rects;
}

std::span<const TextDecorationRect> TextLayout::decorationRects() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? std::span<const TextDecorationRect>(data->decorations)
                           : std::span<const TextDecorationRect>{};
}

std::size_t TextLayout::hash() const noexcept {
    const detail::LayoutData* data = detail::TextLayoutAccess::get(*this);
    return data != nullptr ? data->keyHash : 0u;
}

namespace detail {

LayoutCacheStats layoutCacheStats() {
    return layoutCache().stats();
}

void clearLayoutCache() {
    layoutCache().clear();
}

void setLayoutCacheCapacity(std::size_t capacity) {
    layoutCache().setCapacity(capacity);
}

} // namespace detail

} // namespace jewel
