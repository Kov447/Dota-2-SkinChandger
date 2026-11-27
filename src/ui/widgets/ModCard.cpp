#include "ModCard.h"
#include "StatusBadge.h"
#include "core/I18n.h"
#include "game/HeroCatalog.h"
#include "mods/ModTypes.h"
#include "ui/Icons.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>
#include <QToolButton>
#include <QVBoxLayout>

namespace d2cm {

namespace {
/// Paints a pixmap filling the widget (cropped, rounded top corners).
class Cover : public QWidget {
public:
    Cover(const QPixmap& pm, QWidget* parent) : QWidget(parent), m_pm(pm) { setFixedHeight(140); }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(rect()), 10, 10);
        p.setClipPath(clip);
        const QSizeF src = m_pm.deviceIndependentSize();
        QSizeF s = src;
        s.scale(QSizeF(size()), Qt::KeepAspectRatioByExpanding);
        const QRectF target((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height());
        p.drawPixmap(target, m_pm, QRectF());
    }

private:
    QPixmap m_pm;
};
} // namespace

QPixmap ModCard::thumbnail(const ModRecord& rec, const QSize& size)
{
    const QStringList imgs = rec.previewImagePaths();
    const QString key = QStringLiteral("thumb:%1:%2:%3x%4").arg(rec.id(), rec.manifest.version).arg(size.width()).arg(size.height());
    QPixmap pm;
    if (QPixmapCache::find(key, &pm)) return pm;
    if (!imgs.isEmpty()) {
        QImageReader reader(imgs.first());
        reader.setAutoTransform(true);
        const QImage img = reader.read();
        if (!img.isNull()) {
            const qreal dpr = 2.0;
            QImage scaled = img.scaled(size * dpr, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
            scaled = scaled.copy((scaled.width() - int(size.width() * dpr)) / 2, (scaled.height() - int(size.height() * dpr)) / 2,
                                 int(size.width() * dpr), int(size.height() * dpr));
            pm = QPixmap::fromImage(scaled);
            pm.setDevicePixelRatio(dpr);
        }
    }
    if (pm.isNull()) pm = Icons::coverArt(rec.id(), Icons::iconForCategory(rec.manifest.category), size);
    // Rounded top corners
    QPixmap rounded(pm.size());
    rounded.setDevicePixelRatio(pm.devicePixelRatio());
    rounded.fill(Qt::transparent);
    QPainter p(&rounded);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, size.width(), size.height()), 12, 12);
    p.setClipPath(path);
    p.drawPixmap(0, 0, pm);
    p.end();
    QPixmapCache::insert(key, rounded);
    return rounded;
}

ModCard::ModCard(const ModRecord& rec, bool enabled, QWidget* parent)
    : QFrame(parent), m_id(rec.id()), m_favorite(rec.favorite)
{
    setObjectName(QStringLiteral("ModCard"));
    setCursor(Qt::PointingHandCursor);
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(6, 6, 6, 12);
    l->setSpacing(6);

    l->addWidget(new Cover(thumbnail(rec, QSize(480, 270)), this));

    auto* body = new QVBoxLayout();
    body->setContentsMargins(8, 2, 8, 0);
    body->setSpacing(4);
    auto* top = new QHBoxLayout();
    auto* name = new QLabel(rec.manifest.name, this);
    name->setStyleSheet(QStringLiteral("font-weight:600;font-size:10.5pt;color:#fff;"));
    name->setWordWrap(true);
    top->addWidget(name, 1);
    m_fav = new QToolButton(this);
    m_fav->setIcon(Icons::icon(m_favorite ? QStringLiteral("star-filled") : QStringLiteral("star"),
                               m_favorite ? QColor(0xd8, 0xb2, 0x5e) : QColor(0x8b, 0x93, 0xa7), 18));
    m_fav->setToolTip(T("Favorite"));
    connect(m_fav, &QToolButton::clicked, this, [this] {
        m_favorite = !m_favorite;
        m_fav->setIcon(Icons::icon(m_favorite ? QStringLiteral("star-filled") : QStringLiteral("star"),
                                   m_favorite ? QColor(0xd8, 0xb2, 0x5e) : QColor(0x8b, 0x93, 0xa7), 18));
        Q_EMIT favoriteToggled(m_id, m_favorite);
    });
    top->addWidget(m_fav, 0, Qt::AlignTop);
    body->addLayout(top);

    QString sub = ModTypes::label(rec.manifest.category);
    if (!rec.manifest.hero.isEmpty()) sub += QStringLiteral(" · ") + HeroCatalog::prettify(rec.manifest.hero);
    auto* meta = new QLabel(sub + QStringLiteral(" · v") + rec.manifest.version, this);
    meta->setObjectName(QStringLiteral("Hint"));
    body->addWidget(meta);
    body->addStretch();

    auto* bottom = new QHBoxLayout();
    auto* toggle = new QCheckBox(T("In profile"), this);
    toggle->setChecked(enabled);
    toggle->setToolTip(T("Enable in the active profile"));
    connect(toggle, &QCheckBox::toggled, this, [this](bool on) { Q_EMIT enableToggled(m_id, on); });
    bottom->addWidget(toggle);
    bottom->addStretch();
    m_status = new StatusBadge(this);
    m_status->hide();
    bottom->addWidget(m_status);
    body->addLayout(bottom);
    l->addLayout(body, 1);
}

void ModCard::setStatus(const QString& text, const QString& colorHex)
{
    m_status->set(text, colorHex);
    m_status->setVisible(!text.isEmpty());
}

void ModCard::mouseReleaseEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton && rect().contains(e->pos())) Q_EMIT openRequested(m_id);
    QFrame::mouseReleaseEvent(e);
}

} // namespace d2cm
