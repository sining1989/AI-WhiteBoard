#include "CalligraphyTemplate.h"
#include <QPainter>
#include <QFontDatabase>
#include <QColor>
#include <QDebug>

CalligraphyTemplate::CalligraphyTemplate(QObject* parent)
    : QObject(parent)
    , m_currentStrokeIndex(0)
{
}

// ============================================================
// 字体适配
// ============================================================
QString CalligraphyTemplate::styleName(CalligraphyStyle style)
{
    switch (style) {
    case Style_Kai:  return "楷书";
    case Style_Xing: return "行书";
    case Style_Li:   return "隶书";
    }
    return "楷书";
}

QFont CalligraphyTemplate::styleFont(CalligraphyStyle style)
{
    QFont font;
    // 优先使用系统中已安装的书法字体
    // 实际部署时可打包专业字体资源
    QFontDatabase fdb;  // Qt5 兼容写法（Qt5.x 有实例方法）
    switch (style) {
    case Style_Kai:
        // 楷书
        for (const QString& name : {"楷体", "KaiTi", "AR PL UKai CN",
                                    "STKaiti", "FandolKai"}) {
            if (fdb.hasFamily(name)) { font = QFont(name, 72); break; }
        }
        if (font.family().isEmpty()) font = QFont("SimSun", 72);
        break;
    case Style_Xing:
        // 行书
        for (const QString& name : {"STXingkai", "华文行楷", "行楷"}) {
            if (fdb.hasFamily(name)) { font = QFont(name, 72); break; }
        }
        if (font.family().isEmpty()) font = QFont("SimSun", 72);
        break;
    case Style_Li:
        // 隶书
        for (const QString& name : {"隶书", "LiSu", "STLiti", "FandolFang"}) {
            if (fdb.hasFamily(name)) { font = QFont(name, 72); break; }
        }
        if (font.family().isEmpty()) font = QFont("SimSun", 72);
        break;
    }
    font.setStyleHint(QFont::Serif);
    return font;
}

// ============================================================
// 内置字符集
// ============================================================
QList<QString> CalligraphyTemplate::builtinChars(CalligraphyStyle style)
{
    // 楷书：基础常用字
    QList<QString> kai = {
        "一", "二", "三", "四", "五", "六", "七", "八", "九", "十",
        "人", "大", "小", "山", "水", "火", "木", "土", "日", "月",
        "王", "口", "上", "下", "中", "国", "天", "地", "心", "手",
        "力", "文", "字", "书", "画", "学", "年", "生", "东", "西",
        "永", "飞", "马", "鸟", "鱼", "虫", "云", "雨", "风", "雪"
    };

    // 行书：连笔优美、常用字
    QList<QString> xing = {
        "永", "一", "二", "三", "人", "大", "小", "山", "水", "火",
        "天", "地", "心", "手", "口", "日", "月", "中", "上", "下",
        "风", "云", "雨", "雪", "花", "草", "树", "木", "江", "河",
        "春", "秋", "夏", "冬", "东", "西", "南", "北", "福", "寿"
    };

    // 隶书：古典优雅、适合招牌
    QList<QString> li = {
        "永", "一", "二", "三", "人", "大", "山", "水", "口", "日",
        "月", "中", "上", "下", "天", "地", "心", "手", "福", "寿",
        "德", "仁", "义", "礼", "智", "信", "和", "平", "安", "乐",
        "龙", "凤", "虎", "马", "羊", "猴", "鸡", "犬", "猪", "牛"
    };

    switch (style) {
    case Style_Kai:  return kai;
    case Style_Xing: return xing;
    case Style_Li:   return li;
    default:         return kai;
    }
}

// ============================================================
// 加载字帖模板
// ============================================================
void CalligraphyTemplate::loadTemplate(const QString& charStr,
                                        CalligraphyStyle style)
{
    m_template.character = charStr;
    m_template.style = style;
    m_template.font = styleFont(style);
    m_template.strokes.clear();
    m_currentStrokeIndex = 0;

    // 构建笔画信息
    buildStrokeInfo(charStr, style);

    emit templateLoaded(m_template);
}

void CalligraphyTemplate::buildStrokeInfo(const QString& ch,
                                           CalligraphyStyle style)
{
    // 笔画数据库（按风格分类）
    struct StrokeData {
        QString name;
        QColor  color;
        QList<QPointF> ctrlPoints;  // 归一化控制点 [0,1]
    };

    QMap<QString, QList<StrokeData>> strokeDB;

    // ======== 楷书笔画数据 ========
    if (style == Style_Kai) {
        strokeDB["永"] = {
            {"点",     QColor(220,60,60),   {{0.52,0.08},{0.55,0.15}}},
            {"横",     QColor(255,140,0),   {{0.15,0.28},{0.85,0.28}}},
            {"竖",     QColor(0,160,0),     {{0.5,0.22},{0.5,0.88}}},
            {"竖钩",   QColor(0,100,220),   {{0.5,0.88},{0.42,0.95}}},
            {"撇",     QColor(180,80,0),    {{0.48,0.35},{0.08,0.88}}},
            {"捺",     QColor(100,50,200),  {{0.48,0.38},{0.92,0.88}}}
        };
        strokeDB["一"] = {
            {"横", QColor(220,60,60), {{0.12,0.5},{0.88,0.5}}}
        };
        strokeDB["二"] = {
            {"横", QColor(220,60,60),   {{0.25,0.35},{0.75,0.35}}},
            {"横", QColor(0,120,220),   {{0.15,0.65},{0.85,0.65}}}
        };
        strokeDB["三"] = {
            {"横", QColor(220,60,60),   {{0.28,0.22},{0.72,0.22}}},
            {"横", QColor(0,120,220),   {{0.18,0.5},{0.82,0.5}}},
            {"横", QColor(0,180,80),    {{0.12,0.78},{0.88,0.78}}}
        };
        strokeDB["人"] = {
            {"撇",  QColor(220,60,60),   {{0.52,0.12},{0.12,0.88}}},
            {"捺",  QColor(0,100,220),   {{0.52,0.15},{0.88,0.88}}}
        };
        strokeDB["大"] = {
            {"横",  QColor(220,60,60),   {{0.15,0.35},{0.85,0.35}}},
            {"撇",  QColor(180,80,0),    {{0.52,0.35},{0.1,0.88}}},
            {"捺",  QColor(100,50,200),  {{0.52,0.38},{0.9,0.88}}}
        };
        strokeDB["小"] = {
            {"竖",  QColor(0,120,220),   {{0.5,0.2},{0.5,0.85}}},
            {"左点",QColor(220,60,60),   {{0.32,0.35},{0.22,0.55}}},
            {"右点",QColor(100,50,200),  {{0.68,0.35},{0.78,0.55}}}
        };
        strokeDB["山"] = {
            {"竖",  QColor(0,120,220),   {{0.2,0.55},{0.2,0.9}}},
            {"竖",  QColor(0,120,220),   {{0.5,0.15},{0.5,0.9}}},
            {"横折",QColor(180,80,0),    {{0.2,0.55},{0.8,0.55},{0.8,0.9}}}
        };
        strokeDB["水"] = {
            {"竖钩",QColor(0,120,220),   {{0.5,0.12},{0.5,0.88},{0.42,0.95}}},
            {"横撇",QColor(180,80,0),    {{0.5,0.35},{0.15,0.55}}},
            {"撇",  QColor(220,60,60),   {{0.5,0.35},{0.08,0.85}}},
            {"捺",  QColor(100,50,200),  {{0.5,0.38},{0.92,0.88}}}
        };
        strokeDB["火"] = {
            {"点",  QColor(220,60,60),   {{0.32,0.32},{0.28,0.42}}},
            {"点",  QColor(100,50,200),   {{0.68,0.32},{0.72,0.42}}},
            {"撇",  QColor(180,80,0),     {{0.5,0.35},{0.1,0.88}}},
            {"捺",  QColor(0,120,220),    {{0.5,0.38},{0.9,0.88}}}
        };
        strokeDB["口"] = {
            {"横",  QColor(220,60,60),   {{0.25,0.25},{0.75,0.25}}},
            {"竖",  QColor(0,120,220),   {{0.25,0.25},{0.25,0.75}}},
            {"横",  QColor(180,80,0),    {{0.25,0.75},{0.75,0.75}}}
        };
    }
    // ======== 行书笔画数据 ========
    else if (style == Style_Xing) {
        strokeDB["永"] = {
            {"点",     QColor(220,60,60),   {{0.54,0.06},{0.58,0.12}}},
            {"横",     QColor(255,140,0),   {{0.12,0.3},{0.88,0.26}}},
            {"竖",     QColor(0,160,0),     {{0.52,0.24},{0.48,0.86}}},
            {"撇",     QColor(180,80,0),    {{0.5,0.38},{0.06,0.9}}},
            {"捺",     QColor(100,50,200),  {{0.5,0.4},{0.94,0.86}}}
        };
        strokeDB["一"] = {
            {"横", QColor(220,60,60), {{0.08,0.52},{0.92,0.48}}}
        };
        strokeDB["二"] = {
            {"横", QColor(220,60,60),   {{0.28,0.32},{0.72,0.34}}},
            {"横", QColor(0,120,220),   {{0.12,0.68},{0.88,0.66}}}
        };
        strokeDB["三"] = {
            {"横", QColor(220,60,60),   {{0.3,0.2},{0.7,0.22}}},
            {"横", QColor(0,120,220),   {{0.18,0.48},{0.82,0.52}}},
            {"横", QColor(0,180,80),    {{0.1,0.8},{0.9,0.78}}}
        };
        strokeDB["人"] = {
            {"撇",  QColor(220,60,60),   {{0.54,0.1},{0.08,0.92}}},
            {"捺",  QColor(0,100,220),   {{0.54,0.14},{0.92,0.86}}}
        };
        strokeDB["大"] = {
            {"横",  QColor(220,60,60),   {{0.12,0.36},{0.88,0.32}}},
            {"撇",  QColor(180,80,0),    {{0.54,0.38},{0.06,0.92}}},
            {"捺",  QColor(100,50,200),  {{0.54,0.4},{0.94,0.88}}}
        };
        strokeDB["小"] = {
            {"竖",  QColor(0,120,220),   {{0.52,0.18},{0.46,0.82}}},
            {"点",  QColor(220,60,60),   {{0.28,0.38},{0.18,0.52}}},
            {"点",  QColor(100,50,200),  {{0.72,0.38},{0.82,0.52}}}
        };
        strokeDB["山"] = {
            {"竖",  QColor(0,120,220),   {{0.18,0.52},{0.14,0.92}}},
            {"竖",  QColor(0,120,220),   {{0.52,0.12},{0.48,0.9}}},
            {"横",  QColor(180,80,0),    {{0.16,0.56},{0.86,0.58}}}
        };
        strokeDB["水"] = {
            {"竖",  QColor(0,120,220),   {{0.52,0.1},{0.44,0.88},{0.38,0.94}}},
            {"撇",  QColor(220,60,60),   {{0.48,0.38},{0.04,0.88}}},
            {"捺",  QColor(100,50,200),  {{0.52,0.42},{0.96,0.84}}}
        };
        strokeDB["火"] = {
            {"点",  QColor(220,60,60),   {{0.28,0.34},{0.22,0.44}}},
            {"点",  QColor(100,50,200),   {{0.72,0.34},{0.78,0.44}}},
            {"撇",  QColor(180,80,0),     {{0.52,0.38},{0.06,0.92}}},
            {"捺",  QColor(0,120,220),    {{0.54,0.42},{0.94,0.86}}}
        };
        strokeDB["口"] = {
            {"横",  QColor(220,60,60),   {{0.22,0.28},{0.78,0.24}}},
            {"横",  QColor(0,120,220),   {{0.2,0.52},{0.8,0.48}}},
            {"横",  QColor(180,80,0),    {{0.18,0.76},{0.82,0.72}}}
        };
    }
    // ======== 隶书笔画数据 ========
    else if (style == Style_Li) {
        strokeDB["永"] = {
            {"点",     QColor(220,60,60),   {{0.55,0.05},{0.6,0.12}}},
            {"横（波）",QColor(255,140,0), {{0.08,0.32},{0.92,0.28},{0.95,0.32},{0.85,0.35}}},
            {"竖",     QColor(0,160,0),     {{0.52,0.22},{0.48,0.88}}},
            {"撇",     QColor(180,80,0),    {{0.5,0.35},{0.1,0.85}}},
            {"捺（磔）",QColor(100,50,200),{{0.5,0.4},{0.15,0.7},{0.85,0.9}}}
        };
        strokeDB["一"] = {
            {"横（波）", QColor(220,60,60), {{0.05,0.48},{0.95,0.48},{0.98,0.52},{0.9,0.55}}}
        };
        strokeDB["二"] = {
            {"横",     QColor(220,60,60),   {{0.3,0.3},{0.7,0.3}}},
            {"横（波）",QColor(0,120,220),  {{0.1,0.7},{0.9,0.7},{0.95,0.74},{0.85,0.78}}}
        };
        strokeDB["三"] = {
            {"横",     QColor(220,60,60),   {{0.32,0.18},{0.68,0.18}}},
            {"横",     QColor(0,120,220),   {{0.22,0.48},{0.78,0.48}}},
            {"横（波）",QColor(0,180,80),  {{0.08,0.82},{0.92,0.82},{0.96,0.86},{0.88,0.9}}}
        };
        strokeDB["人"] = {
            {"撇",  QColor(220,60,60),   {{0.54,0.1},{0.12,0.88}}},
            {"捺（磔）",QColor(0,100,220),{{0.54,0.15},{0.2,0.6},{0.92,0.88}}}
        };
        strokeDB["大"] = {
            {"横",  QColor(220,60,60),   {{0.12,0.35},{0.88,0.32}}},
            {"撇",  QColor(180,80,0),    {{0.52,0.38},{0.08,0.88}}},
            {"捺（磔）",QColor(100,50,200),{{0.52,0.42},{0.18,0.65},{0.94,0.88}}}
        };
        strokeDB["山"] = {
            {"竖",  QColor(0,120,220),   {{0.18,0.55},{0.16,0.92}}},
            {"竖",  QColor(0,120,220),   {{0.5,0.12},{0.48,0.9}}},
            {"横折",QColor(180,80,0),    {{0.16,0.58},{0.84,0.55},{0.82,0.92}}}
        };
        strokeDB["水"] = {
            {"竖钩",QColor(0,120,220),   {{0.52,0.1},{0.48,0.86},{0.4,0.94}}},
            {"横",  QColor(220,60,60),   {{0.35,0.38},{0.15,0.42}}},
            {"撇",  QColor(180,80,0),    {{0.5,0.4},{0.1,0.84}}},
            {"捺（磔）",QColor(100,50,200),{{0.52,0.44},{0.2,0.65},{0.94,0.88}}}
        };
        strokeDB["福"] = {
            {"横",  QColor(220,60,60),   {{0.18,0.12},{0.82,0.1}}},
            {"竖",  QColor(0,120,220),   {{0.28,0.12},{0.28,0.4}}},
            {"横",  QColor(180,80,0),    {{0.15,0.4},{0.85,0.38}}},
            {"竖",  QColor(0,160,0),     {{0.5,0.12},{0.5,0.9}}},
            {"横（波）",QColor(100,50,200),{{0.1,0.9},{0.9,0.88},{0.95,0.92},{0.85,0.95}}}
        };
        strokeDB["寿"] = {
            {"横",  QColor(220,60,60),   {{0.15,0.08},{0.85,0.08}}},
            {"横",  QColor(0,120,220),   {{0.2,0.22},{0.8,0.22}}},
            {"竖",  QColor(0,160,0),     {{0.5,0.12},{0.5,0.88}}},
            {"横（波）",QColor(100,50,200),{{0.1,0.92},{0.9,0.9},{0.95,0.94},{0.85,0.98}}}
        };
    }

    // 通用处理：未收录的字使用简化示例
    QList<StrokeData> strokes = strokeDB.value(ch, {
        {"横", QColor(220,60,60), {{0.15,0.5},{0.85,0.5}}},
        {"竖", QColor(0,120,220), {{0.5,0.15},{0.5,0.85}}}
    });

    // 将归一化控制点转为路径（基于100x100单元格）
    QRectF unitRect(0, 0, 100, 100);
    for (int i = 0; i < strokes.size(); ++i) {
        const auto& sd = strokes[i];
        StrokeInfo info;
        info.name  = sd.name;
        info.color = sd.color;
        info.order = i + 1;

        QPainterPath p;
        if (!sd.ctrlPoints.isEmpty()) {
            QPointF start = QPointF(sd.ctrlPoints[0].x() * 100,
                                    sd.ctrlPoints[0].y() * 100);
            p.moveTo(start);
            for (int j = 1; j < sd.ctrlPoints.size(); ++j) {
                QPointF pt = QPointF(sd.ctrlPoints[j].x() * 100,
                                     sd.ctrlPoints[j].y() * 100);
                if (j == 1 && sd.ctrlPoints.size() == 2) {
                    p.lineTo(pt);
                } else {
                    p.lineTo(pt);
                }
            }
        }
        info.path = p;
        m_template.strokes.append(info);
    }
}

// ============================================================
// 渲染字帖底图
// ============================================================
QImage CalligraphyTemplate::renderTemplate(const QSize& size,
                                            qreal opacity) const
{
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);

    QPainter painter(&img);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::TextAntialiasing, true);
    painter.setOpacity(opacity);

    // 绘制汉字
    QFont font = m_template.font;
    font.setPixelSize(size.height() * 0.85);
    painter.setFont(font);
    painter.setPen(QColor(100, 100, 200)); // 淡蓝色字帖底图

    QRectF rect(0, 0, size.width(), size.height());
    painter.drawText(rect, Qt::AlignCenter, m_template.character);

    painter.end();
    return img;
}

// ============================================================
// 米字格辅助线
// ============================================================
QPainterPath CalligraphyTemplate::getGuideLines(const QRectF& rect,
                                                  bool miGrid) const
{
    QPainterPath path;
    qreal cx = rect.center().x();
    qreal cy = rect.center().y();

    if (miGrid) {
        // 米字格：外框 + 十字 + 对角线
        path.addRect(rect);
        // 十字线
        path.moveTo(cx, rect.top());
        path.lineTo(cx, rect.bottom());
        path.moveTo(rect.left(), cy);
        path.lineTo(rect.right(), cy);
        // 对角线
        path.moveTo(rect.topLeft());
        path.lineTo(rect.bottomRight());
        path.moveTo(rect.topRight());
        path.lineTo(rect.bottomLeft());
    } else {
        // 九宫格
        qreal dx = rect.width() / 3.0;
        qreal dy = rect.height() / 3.0;
        path.addRect(rect);
        for (int i = 1; i <= 2; ++i) {
            path.moveTo(rect.left() + dx*i, rect.top());
            path.lineTo(rect.left() + dx*i, rect.bottom());
            path.moveTo(rect.left(), rect.top() + dy*i);
            path.lineTo(rect.right(), rect.top() + dy*i);
        }
    }
    return path;
}

StrokeInfo CalligraphyTemplate::currentStrokeHint() const
{
    if (m_currentStrokeIndex < m_template.strokes.size())
        return m_template.strokes[m_currentStrokeIndex];
    return StrokeInfo();
}

void CalligraphyTemplate::advanceStroke()
{
    if (m_currentStrokeIndex < m_template.strokes.size() - 1) {
        m_currentStrokeIndex++;
        emit strokeChanged(m_currentStrokeIndex);
    }
}

void CalligraphyTemplate::resetStroke()
{
    m_currentStrokeIndex = 0;
    emit strokeChanged(0);
}
