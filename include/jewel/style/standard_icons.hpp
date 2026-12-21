#pragma once

/// @file
/// @brief 框架内置的标准图标：语义枚举与按需编译期取用接口。
///
/// 每枚图标在独立翻译单元中实现；只有实际调用 `standardIcon<...>()` 的图标会进入
/// 链接产物，未使用的图标不会被链接。图标数据来自 Lucide 1.94.0（ISC），
/// 许可文本随仓库的图标资源目录一并分发。

#include <jewel/core/export.hpp>
#include <jewel/graphics/svg_document.hpp>

#include <cstddef>
#include <cstdint>

namespace jewel::style {

/// @brief 框架内置的标准图标。
///
/// 控件只按语义取图，实际路径由随附的 Lucide 图标集提供；应用通过
/// `standardIcon<StandardIcon::X>()` 按需取用。
enum class StandardIcon : std::uint8_t {
    Undo, ///< 撤销。
    Redo, ///< 重做。
    Cut, ///< 剪切。
    Copy, ///< 复制。
    Paste, ///< 粘贴。
    SelectAll, ///< 全选。
    Close, ///< 关闭。
    Minimize, ///< 最小化。
    Maximize, ///< 最大化。
    Restore, ///< 还原窗口。
    Search, ///< 搜索。
    Menu, ///< 菜单。
    Home, ///< 主页。
    Folder, ///< 文件夹。
    Settings, ///< 设置。
    ArrowUp, ///< 向上箭头。
    ArrowDown, ///< 向下箭头。
    ArrowLeft, ///< 向左箭头。
    ArrowRight, ///< 向右箭头。
    ChevronUp, ///< 向上展开。
    ChevronDown, ///< 向下展开。
    ChevronLeft, ///< 向左导航。
    ChevronRight, ///< 向右导航。
    Move, ///< 移动。
    ExternalLink, ///< 外部链接。
    Link, ///< 链接。
    Unlink, ///< 取消链接。
    MoreHorizontal, ///< 更多（水平）。
    MoreVertical, ///< 更多（垂直）。
    RefreshCw, ///< 刷新。
    RotateCcw, ///< 逆时针旋转。
    RotateCw, ///< 顺时针旋转。
    Expand, ///< 展开。
    Shrink, ///< 收起。
    PanelLeft, ///< 左侧面板。
    PanelRight, ///< 右侧面板。
    PanelTop, ///< 顶部面板。
    PanelBottom, ///< 底部面板。
    Plus, ///< 添加。
    Check, ///< 确认。
    Pencil, ///< 编辑。
    Trash, ///< 删除。
    Save, ///< 保存。
    Download, ///< 下载。
    Upload, ///< 上传。
    Share, ///< 分享。
    Paperclip, ///< 附件。
    Printer, ///< 打印。
    Archive, ///< 归档。
    Eraser, ///< 清除。
    Paintbrush, ///< 绘制。
    Clipboard, ///< 剪贴板。
    ClipboardCheck, ///< 剪贴板已完成。
    ClipboardList, ///< 剪贴板列表。
    Filter, ///< 筛选。
    ListFilter, ///< 列表筛选。
    SlidersHorizontal, ///< 水平调节。
    ArrowUpDown, ///< 排序。
    History, ///< 历史记录。
    File, ///< 文件。
    FileText, ///< 文本文档。
    FileCode, ///< 代码文件。
    FileImage, ///< 图像文件。
    FileAudio, ///< 音频文件。
    FileVideo, ///< 视频文件。
    FileSpreadsheet, ///< 表格文件。
    FileArchive, ///< 压缩文件。
    FilePlus, ///< 新建文件。
    FileCheck, ///< 文件已确认。
    FileX, ///< 文件错误。
    FolderOpen, ///< 打开文件夹。
    FolderPlus, ///< 新建文件夹。
    HardDrive, ///< 磁盘。
    Database, ///< 数据库。
    Cloud, ///< 云端。
    CloudDownload, ///< 云端下载。
    CloudUpload, ///< 云端上传。
    Server, ///< 服务器。
    Package, ///< 包。
    Box, ///< 盒子。
    Info, ///< 信息。
    CircleAlert, ///< 警告。
    TriangleAlert, ///< 三角形警告。
    CircleCheck, ///< 成功。
    CircleX, ///< 错误。
    CircleHelp, ///< 帮助。
    Bell, ///< 通知。
    BellOff, ///< 关闭通知。
    Star, ///< 收藏。
    Heart, ///< 喜欢。
    Bookmark, ///< 书签。
    Flag, ///< 标记。
    Lock, ///< 锁定。
    Unlock, ///< 解锁。
    Eye, ///< 可见。
    EyeOff, ///< 隐藏。
    Loader, ///< 加载中。
    Clock, ///< 时钟。
    Calendar, ///< 日历。
    Timer, ///< 计时器。
    AlarmClock, ///< 闹钟。
    Image, ///< 图像。
    Camera, ///< 相机。
    Video, ///< 视频。
    Music, ///< 音乐。
    Mic, ///< 麦克风。
    Play, ///< 播放。
    Pause, ///< 暂停。
    SkipBack, ///< 上一项。
    SkipForward, ///< 下一项。
    Volume, ///< 音量。
    VolumeX, ///< 静音。
    Monitor, ///< 显示器。
    Laptop, ///< 笔记本电脑。
    Smartphone, ///< 手机。
    Tablet, ///< 平板电脑。
    Keyboard, ///< 键盘。
    MousePointer, ///< 鼠标指针。
    Wifi, ///< 无线网络。
    WifiOff, ///< 无线网络断开。
    Bluetooth, ///< 蓝牙。
    Battery, ///< 电池。
    Power, ///< 电源。
    ZoomIn, ///< 放大。
    ZoomOut, ///< 缩小。
    User, ///< 用户。
    UserPlus, ///< 添加用户。
    UserMinus, ///< 移除用户。
    Users, ///< 用户组。
    UserCheck, ///< 已验证用户。
    Mail, ///< 邮件。
    Inbox, ///< 收件箱。
    Send, ///< 发送。
    MessageSquare, ///< 消息。
    MessageCircle, ///< 聊天。
    Phone, ///< 电话。
    AtSign, ///< 提及。
    LayoutGrid, ///< 网格布局。
    LayoutList, ///< 列表布局。
    LayoutDashboard, ///< 仪表板布局。
    List, ///< 列表。
    Table, ///< 表格。
    Columns2, ///< 双列。
    Rows2, ///< 双行。
    Grid3x3, ///< 九宫格。
    GripVertical, ///< 垂直拖动手柄。
    GripHorizontal, ///< 水平拖动手柄。
    Code, ///< 代码。
    Terminal, ///< 终端。
    Bug, ///< 缺陷。
    GitBranch, ///< 分支。
    GitMerge, ///< 合并。
    GitPullRequest, ///< 拉取请求。
    GitCommit, ///< 提交。
    Cpu, ///< 处理器。
    MemoryStick, ///< 内存。
    Network, ///< 网络。
    Component, ///< 组件。
    Key, ///< 密钥。
    KeyRound, ///< 密钥（圆形）。
    Shield, ///< 盾牌。
    ShieldCheck, ///< 安全验证。
    ShieldAlert, ///< 安全警告。
    Fingerprint, ///< 指纹。
    Sun, ///< 浅色主题。
    Moon, ///< 深色主题。
    Palette, ///< 调色板。
    Type, ///< 字体。
    Languages, ///< 语言。
    Contrast, ///< 对比度。
    Globe, ///< 全球。
    MapPin, ///< 位置。
    Compass, ///< 指南针。
    ShoppingCart, ///< 购物车。
    CreditCard, ///< 信用卡。
    Wallet, ///< 钱包。
    Tag, ///< 标签。
    Wrench, ///< 工具。
    Lightbulb, ///< 提示。
    Activity, ///< 活动状态。
    BarChart, ///< 柱状图。
    PieChart, ///< 饼图。
    TrendingUp, ///< 上升趋势。
    TrendingDown, ///< 下降趋势。
    Calculator, ///< 计算器。
    Newspaper, ///< 新闻。
    BookOpen, ///< 打开的书。
    GraduationCap, ///< 教育。
    Briefcase, ///< 公文包。
    Building, ///< 建筑。
    Coffee, ///< 咖啡。
};

/// @brief 标准图标枚举项数量。
inline constexpr std::size_t kStandardIconCount = 191;

/// @brief 取用一枚内置标准图标。
///
/// 每个有效 `StandardIcon` 都有显式特化，实现位于独立翻译单元；只有被引用的
/// 特化会进入最终可执行文件。未定义的枚举值走主模板并返回空文档。
/// @tparam Icon 标准图标。
/// @return 24×24 用户坐标的矢量文档；`currentColor` 由使用处按内容色解析。
template <StandardIcon Icon>
SvgDocument standardIcon() {
    return SvgDocument{};
}

/// @brief 取用 `StandardIcon::Undo`（撤销。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Undo>();

/// @brief 取用 `StandardIcon::Redo`（重做。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Redo>();

/// @brief 取用 `StandardIcon::Cut`（剪切。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Cut>();

/// @brief 取用 `StandardIcon::Copy`（复制。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Copy>();

/// @brief 取用 `StandardIcon::Paste`（粘贴。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Paste>();

/// @brief 取用 `StandardIcon::SelectAll`（全选。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::SelectAll>();

/// @brief 取用 `StandardIcon::Close`（关闭。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Close>();

/// @brief 取用 `StandardIcon::Minimize`（最小化。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Minimize>();

/// @brief 取用 `StandardIcon::Maximize`（最大化。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Maximize>();

/// @brief 取用 `StandardIcon::Restore`（还原窗口。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Restore>();

/// @brief 取用 `StandardIcon::Search`（搜索。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Search>();

/// @brief 取用 `StandardIcon::Menu`（菜单。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Menu>();

/// @brief 取用 `StandardIcon::Home`（主页。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Home>();

/// @brief 取用 `StandardIcon::Folder`（文件夹。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Folder>();

/// @brief 取用 `StandardIcon::Settings`（设置。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Settings>();

/// @brief 取用 `StandardIcon::ArrowUp`（向上箭头。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ArrowUp>();

/// @brief 取用 `StandardIcon::ArrowDown`（向下箭头。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ArrowDown>();

/// @brief 取用 `StandardIcon::ArrowLeft`（向左箭头。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ArrowLeft>();

/// @brief 取用 `StandardIcon::ArrowRight`（向右箭头。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ArrowRight>();

/// @brief 取用 `StandardIcon::ChevronUp`（向上展开。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ChevronUp>();

/// @brief 取用 `StandardIcon::ChevronDown`（向下展开。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ChevronDown>();

/// @brief 取用 `StandardIcon::ChevronLeft`（向左导航。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ChevronLeft>();

/// @brief 取用 `StandardIcon::ChevronRight`（向右导航。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ChevronRight>();

/// @brief 取用 `StandardIcon::Move`（移动。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Move>();

/// @brief 取用 `StandardIcon::ExternalLink`（外部链接。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ExternalLink>();

/// @brief 取用 `StandardIcon::Link`（链接。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Link>();

/// @brief 取用 `StandardIcon::Unlink`（取消链接。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Unlink>();

/// @brief 取用 `StandardIcon::MoreHorizontal`（更多（水平）。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MoreHorizontal>();

/// @brief 取用 `StandardIcon::MoreVertical`（更多（垂直）。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MoreVertical>();

/// @brief 取用 `StandardIcon::RefreshCw`（刷新。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::RefreshCw>();

/// @brief 取用 `StandardIcon::RotateCcw`（逆时针旋转。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::RotateCcw>();

/// @brief 取用 `StandardIcon::RotateCw`（顺时针旋转。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::RotateCw>();

/// @brief 取用 `StandardIcon::Expand`（展开。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Expand>();

/// @brief 取用 `StandardIcon::Shrink`（收起。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Shrink>();

/// @brief 取用 `StandardIcon::PanelLeft`（左侧面板。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::PanelLeft>();

/// @brief 取用 `StandardIcon::PanelRight`（右侧面板。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::PanelRight>();

/// @brief 取用 `StandardIcon::PanelTop`（顶部面板。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::PanelTop>();

/// @brief 取用 `StandardIcon::PanelBottom`（底部面板。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::PanelBottom>();

/// @brief 取用 `StandardIcon::Plus`（添加。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Plus>();

/// @brief 取用 `StandardIcon::Check`（确认。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Check>();

/// @brief 取用 `StandardIcon::Pencil`（编辑。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Pencil>();

/// @brief 取用 `StandardIcon::Trash`（删除。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Trash>();

/// @brief 取用 `StandardIcon::Save`（保存。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Save>();

/// @brief 取用 `StandardIcon::Download`（下载。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Download>();

/// @brief 取用 `StandardIcon::Upload`（上传。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Upload>();

/// @brief 取用 `StandardIcon::Share`（分享。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Share>();

/// @brief 取用 `StandardIcon::Paperclip`（附件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Paperclip>();

/// @brief 取用 `StandardIcon::Printer`（打印。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Printer>();

/// @brief 取用 `StandardIcon::Archive`（归档。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Archive>();

/// @brief 取用 `StandardIcon::Eraser`（清除。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Eraser>();

/// @brief 取用 `StandardIcon::Paintbrush`（绘制。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Paintbrush>();

/// @brief 取用 `StandardIcon::Clipboard`（剪贴板。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Clipboard>();

/// @brief 取用 `StandardIcon::ClipboardCheck`（剪贴板已完成。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ClipboardCheck>();

/// @brief 取用 `StandardIcon::ClipboardList`（剪贴板列表。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ClipboardList>();

/// @brief 取用 `StandardIcon::Filter`（筛选。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Filter>();

/// @brief 取用 `StandardIcon::ListFilter`（列表筛选。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ListFilter>();

/// @brief 取用 `StandardIcon::SlidersHorizontal`（水平调节。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::SlidersHorizontal>();

/// @brief 取用 `StandardIcon::ArrowUpDown`（排序。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ArrowUpDown>();

/// @brief 取用 `StandardIcon::History`（历史记录。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::History>();

/// @brief 取用 `StandardIcon::File`（文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::File>();

/// @brief 取用 `StandardIcon::FileText`（文本文档。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileText>();

/// @brief 取用 `StandardIcon::FileCode`（代码文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileCode>();

/// @brief 取用 `StandardIcon::FileImage`（图像文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileImage>();

/// @brief 取用 `StandardIcon::FileAudio`（音频文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileAudio>();

/// @brief 取用 `StandardIcon::FileVideo`（视频文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileVideo>();

/// @brief 取用 `StandardIcon::FileSpreadsheet`（表格文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileSpreadsheet>();

/// @brief 取用 `StandardIcon::FileArchive`（压缩文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileArchive>();

/// @brief 取用 `StandardIcon::FilePlus`（新建文件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FilePlus>();

/// @brief 取用 `StandardIcon::FileCheck`（文件已确认。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileCheck>();

/// @brief 取用 `StandardIcon::FileX`（文件错误。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FileX>();

/// @brief 取用 `StandardIcon::FolderOpen`（打开文件夹。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FolderOpen>();

/// @brief 取用 `StandardIcon::FolderPlus`（新建文件夹。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::FolderPlus>();

/// @brief 取用 `StandardIcon::HardDrive`（磁盘。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::HardDrive>();

/// @brief 取用 `StandardIcon::Database`（数据库。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Database>();

/// @brief 取用 `StandardIcon::Cloud`（云端。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Cloud>();

/// @brief 取用 `StandardIcon::CloudDownload`（云端下载。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CloudDownload>();

/// @brief 取用 `StandardIcon::CloudUpload`（云端上传。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CloudUpload>();

/// @brief 取用 `StandardIcon::Server`（服务器。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Server>();

/// @brief 取用 `StandardIcon::Package`（包。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Package>();

/// @brief 取用 `StandardIcon::Box`（盒子。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Box>();

/// @brief 取用 `StandardIcon::Info`（信息。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Info>();

/// @brief 取用 `StandardIcon::CircleAlert`（警告。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CircleAlert>();

/// @brief 取用 `StandardIcon::TriangleAlert`（三角形警告。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::TriangleAlert>();

/// @brief 取用 `StandardIcon::CircleCheck`（成功。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CircleCheck>();

/// @brief 取用 `StandardIcon::CircleX`（错误。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CircleX>();

/// @brief 取用 `StandardIcon::CircleHelp`（帮助。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CircleHelp>();

/// @brief 取用 `StandardIcon::Bell`（通知。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Bell>();

/// @brief 取用 `StandardIcon::BellOff`（关闭通知。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::BellOff>();

/// @brief 取用 `StandardIcon::Star`（收藏。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Star>();

/// @brief 取用 `StandardIcon::Heart`（喜欢。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Heart>();

/// @brief 取用 `StandardIcon::Bookmark`（书签。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Bookmark>();

/// @brief 取用 `StandardIcon::Flag`（标记。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Flag>();

/// @brief 取用 `StandardIcon::Lock`（锁定。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Lock>();

/// @brief 取用 `StandardIcon::Unlock`（解锁。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Unlock>();

/// @brief 取用 `StandardIcon::Eye`（可见。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Eye>();

/// @brief 取用 `StandardIcon::EyeOff`（隐藏。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::EyeOff>();

/// @brief 取用 `StandardIcon::Loader`（加载中。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Loader>();

/// @brief 取用 `StandardIcon::Clock`（时钟。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Clock>();

/// @brief 取用 `StandardIcon::Calendar`（日历。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Calendar>();

/// @brief 取用 `StandardIcon::Timer`（计时器。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Timer>();

/// @brief 取用 `StandardIcon::AlarmClock`（闹钟。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::AlarmClock>();

/// @brief 取用 `StandardIcon::Image`（图像。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Image>();

/// @brief 取用 `StandardIcon::Camera`（相机。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Camera>();

/// @brief 取用 `StandardIcon::Video`（视频。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Video>();

/// @brief 取用 `StandardIcon::Music`（音乐。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Music>();

/// @brief 取用 `StandardIcon::Mic`（麦克风。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Mic>();

/// @brief 取用 `StandardIcon::Play`（播放。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Play>();

/// @brief 取用 `StandardIcon::Pause`（暂停。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Pause>();

/// @brief 取用 `StandardIcon::SkipBack`（上一项。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::SkipBack>();

/// @brief 取用 `StandardIcon::SkipForward`（下一项。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::SkipForward>();

/// @brief 取用 `StandardIcon::Volume`（音量。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Volume>();

/// @brief 取用 `StandardIcon::VolumeX`（静音。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::VolumeX>();

/// @brief 取用 `StandardIcon::Monitor`（显示器。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Monitor>();

/// @brief 取用 `StandardIcon::Laptop`（笔记本电脑。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Laptop>();

/// @brief 取用 `StandardIcon::Smartphone`（手机。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Smartphone>();

/// @brief 取用 `StandardIcon::Tablet`（平板电脑。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Tablet>();

/// @brief 取用 `StandardIcon::Keyboard`（键盘。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Keyboard>();

/// @brief 取用 `StandardIcon::MousePointer`（鼠标指针。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MousePointer>();

/// @brief 取用 `StandardIcon::Wifi`（无线网络。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Wifi>();

/// @brief 取用 `StandardIcon::WifiOff`（无线网络断开。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::WifiOff>();

/// @brief 取用 `StandardIcon::Bluetooth`（蓝牙。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Bluetooth>();

/// @brief 取用 `StandardIcon::Battery`（电池。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Battery>();

/// @brief 取用 `StandardIcon::Power`（电源。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Power>();

/// @brief 取用 `StandardIcon::ZoomIn`（放大。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ZoomIn>();

/// @brief 取用 `StandardIcon::ZoomOut`（缩小。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ZoomOut>();

/// @brief 取用 `StandardIcon::User`（用户。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::User>();

/// @brief 取用 `StandardIcon::UserPlus`（添加用户。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::UserPlus>();

/// @brief 取用 `StandardIcon::UserMinus`（移除用户。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::UserMinus>();

/// @brief 取用 `StandardIcon::Users`（用户组。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Users>();

/// @brief 取用 `StandardIcon::UserCheck`（已验证用户。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::UserCheck>();

/// @brief 取用 `StandardIcon::Mail`（邮件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Mail>();

/// @brief 取用 `StandardIcon::Inbox`（收件箱。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Inbox>();

/// @brief 取用 `StandardIcon::Send`（发送。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Send>();

/// @brief 取用 `StandardIcon::MessageSquare`（消息。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MessageSquare>();

/// @brief 取用 `StandardIcon::MessageCircle`（聊天。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MessageCircle>();

/// @brief 取用 `StandardIcon::Phone`（电话。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Phone>();

/// @brief 取用 `StandardIcon::AtSign`（提及。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::AtSign>();

/// @brief 取用 `StandardIcon::LayoutGrid`（网格布局。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::LayoutGrid>();

/// @brief 取用 `StandardIcon::LayoutList`（列表布局。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::LayoutList>();

/// @brief 取用 `StandardIcon::LayoutDashboard`（仪表板布局。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::LayoutDashboard>();

/// @brief 取用 `StandardIcon::List`（列表。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::List>();

/// @brief 取用 `StandardIcon::Table`（表格。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Table>();

/// @brief 取用 `StandardIcon::Columns2`（双列。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Columns2>();

/// @brief 取用 `StandardIcon::Rows2`（双行。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Rows2>();

/// @brief 取用 `StandardIcon::Grid3x3`（九宫格。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Grid3x3>();

/// @brief 取用 `StandardIcon::GripVertical`（垂直拖动手柄。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GripVertical>();

/// @brief 取用 `StandardIcon::GripHorizontal`（水平拖动手柄。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GripHorizontal>();

/// @brief 取用 `StandardIcon::Code`（代码。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Code>();

/// @brief 取用 `StandardIcon::Terminal`（终端。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Terminal>();

/// @brief 取用 `StandardIcon::Bug`（缺陷。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Bug>();

/// @brief 取用 `StandardIcon::GitBranch`（分支。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GitBranch>();

/// @brief 取用 `StandardIcon::GitMerge`（合并。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GitMerge>();

/// @brief 取用 `StandardIcon::GitPullRequest`（拉取请求。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GitPullRequest>();

/// @brief 取用 `StandardIcon::GitCommit`（提交。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GitCommit>();

/// @brief 取用 `StandardIcon::Cpu`（处理器。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Cpu>();

/// @brief 取用 `StandardIcon::MemoryStick`（内存。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MemoryStick>();

/// @brief 取用 `StandardIcon::Network`（网络。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Network>();

/// @brief 取用 `StandardIcon::Component`（组件。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Component>();

/// @brief 取用 `StandardIcon::Key`（密钥。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Key>();

/// @brief 取用 `StandardIcon::KeyRound`（密钥（圆形）。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::KeyRound>();

/// @brief 取用 `StandardIcon::Shield`（盾牌。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Shield>();

/// @brief 取用 `StandardIcon::ShieldCheck`（安全验证。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ShieldCheck>();

/// @brief 取用 `StandardIcon::ShieldAlert`（安全警告。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ShieldAlert>();

/// @brief 取用 `StandardIcon::Fingerprint`（指纹。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Fingerprint>();

/// @brief 取用 `StandardIcon::Sun`（浅色主题。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Sun>();

/// @brief 取用 `StandardIcon::Moon`（深色主题。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Moon>();

/// @brief 取用 `StandardIcon::Palette`（调色板。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Palette>();

/// @brief 取用 `StandardIcon::Type`（字体。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Type>();

/// @brief 取用 `StandardIcon::Languages`（语言。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Languages>();

/// @brief 取用 `StandardIcon::Contrast`（对比度。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Contrast>();

/// @brief 取用 `StandardIcon::Globe`（全球。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Globe>();

/// @brief 取用 `StandardIcon::MapPin`（位置。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::MapPin>();

/// @brief 取用 `StandardIcon::Compass`（指南针。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Compass>();

/// @brief 取用 `StandardIcon::ShoppingCart`（购物车。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::ShoppingCart>();

/// @brief 取用 `StandardIcon::CreditCard`（信用卡。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::CreditCard>();

/// @brief 取用 `StandardIcon::Wallet`（钱包。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Wallet>();

/// @brief 取用 `StandardIcon::Tag`（标签。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Tag>();

/// @brief 取用 `StandardIcon::Wrench`（工具。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Wrench>();

/// @brief 取用 `StandardIcon::Lightbulb`（提示。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Lightbulb>();

/// @brief 取用 `StandardIcon::Activity`（活动状态。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Activity>();

/// @brief 取用 `StandardIcon::BarChart`（柱状图。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::BarChart>();

/// @brief 取用 `StandardIcon::PieChart`（饼图。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::PieChart>();

/// @brief 取用 `StandardIcon::TrendingUp`（上升趋势。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::TrendingUp>();

/// @brief 取用 `StandardIcon::TrendingDown`（下降趋势。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::TrendingDown>();

/// @brief 取用 `StandardIcon::Calculator`（计算器。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Calculator>();

/// @brief 取用 `StandardIcon::Newspaper`（新闻。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Newspaper>();

/// @brief 取用 `StandardIcon::BookOpen`（打开的书。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::BookOpen>();

/// @brief 取用 `StandardIcon::GraduationCap`（教育。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::GraduationCap>();

/// @brief 取用 `StandardIcon::Briefcase`（公文包。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Briefcase>();

/// @brief 取用 `StandardIcon::Building`（建筑。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Building>();

/// @brief 取用 `StandardIcon::Coffee`（咖啡。）
/// @return 图标文档。
template <>
JEWEL_API SvgDocument standardIcon<StandardIcon::Coffee>();

} // namespace jewel::style
