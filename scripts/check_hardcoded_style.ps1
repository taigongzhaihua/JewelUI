# 硬编码样式扫描（设计 08 §9、S4.7）。
#
# 控件的颜色、字体与动效时长必须来自主题 token 或语义角色：控件里写死色值会让设计语言
# 切换失效，也让"对比度/深色模式"这类全局修正无从下手。扫描范围是 UI 层（`src/ui`），
# 主题与设计包本身定义 token，测试与示例允许写具体值。
#
# 用法：powershell -ExecutionPolicy Bypass -File scripts/check_hardcoded_style.ps1
# 退出码：0 通过，1 发现问题，2 路径错误。

param(
    [string]$Root = (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path))
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$uiDirectory = Join-Path $Root 'src\ui'
if (-not (Test-Path -LiteralPath $uiDirectory)) {
    Write-Output "找不到待扫描目录：$uiDirectory"
    exit 2
}

# 每条规则：说明 + 生效目录 + 匹配正则 + 修改建议。
#
# 只匹配会真正落到像素或时间上的写法，避免误报：`render::ClearColor color{}` 是类型
# 声明而不是写死的颜色；渲染循环的帧间隔属于基础设施，不属于界面动效，因此动效规则只在
# 控件目录生效。
$rules = @(
    @{
        Name  = '写死的颜色'
        Scope = 'src\ui'
        Regex = 'Color::from(Argb|Hex)\s*\(|Color\s*\{\s*-?\d'
        Hint  = '改用主题角色（theme().brush(ColorRole::...)）或设计包 token'
    },
    @{
        Name  = '写死的字体族'
        Scope = 'src\ui'
        Regex = '"(Segoe UI|Microsoft YaHei|Roboto|Arial|Consolas|Times New Roman)[^"]*"'
        Hint  = '改用主题排版 token（TypeScale / Font）'
    },
    @{
        Name  = '写死的动效时长'
        Scope = 'src\ui\controls'
        Regex = '(milliseconds|Duration)\s*[({]\s*\d'
        Hint  = '改用 MotionToken 或主题的动效表'
    }
)

$extensions = @('.cpp', '.hpp', '.h', '.inl')
$violations = New-Object System.Collections.Generic.List[string]
$scanned = 0

Get-ChildItem -LiteralPath $uiDirectory -Recurse -File |
    Where-Object { $extensions -contains $_.Extension } |
    Sort-Object FullName |
    ForEach-Object {
        $file = $_
        $scanned++
        $relative = $file.FullName.Substring($Root.Length).TrimStart('\', '/')
        $lineNumber = 0
        foreach ($line in (Get-Content -LiteralPath $file.FullName -Encoding UTF8)) {
            $lineNumber++
            # 纯注释行不参与扫描：说明为什么这样做是允许的。
            $trimmed = $line.TrimStart()
            if ($trimmed.StartsWith('//') -or $trimmed.StartsWith('*')) {
                continue
            }
            foreach ($rule in $rules) {
                if (-not $relative.StartsWith($rule.Scope)) {
                    continue
                }
                if ($line -match $rule.Regex) {
                    $violations.Add(('{0}:{1}: {2}：{3}' -f $relative, $lineNumber, $rule.Name, $rule.Hint))
                    break
                }
            }
        }
    }

if ($violations.Count -gt 0) {
    $violations | ForEach-Object { Write-Output $_ }
    Write-Output ''
    Write-Output ("{0} 处硬编码样式，{1} 个文件" -f $violations.Count, $scanned)
    exit 1
}

Write-Output ("硬编码样式扫描通过：{0} 个文件" -f $scanned)
exit 0