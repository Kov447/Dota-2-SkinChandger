#include "Card.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace d2cm {

Card::Card(const QString& title, QWidget* parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("Card"));
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(18, 16, 18, 16);
    outer->setSpacing(12);
    m_header = new QWidget(this);
    auto* h = new QHBoxLayout(m_header);
    h->setContentsMargins(0, 0, 0, 0);
    m_title = new QLabel(title, m_header);
    m_title->setObjectName(QStringLiteral("SectionTitle"));
    h->addWidget(m_title);
    h->addStretch();
    outer->addWidget(m_header);
    m_header->setVisible(!title.isEmpty());
    m_body = new QVBoxLayout();
    m_body->setSpacing(10);
    outer->addLayout(m_body);
}

void Card::setTitle(const QString& t)
{
    m_title->setText(t);
    m_header->setVisible(!t.isEmpty());
}

void Card::addHeaderWidget(QWidget* w)
{
    static_cast<QHBoxLayout*>(m_header->layout())->addWidget(w);
    m_header->setVisible(true);
}

StatTile::StatTile(const QString& label, const QString& value, QWidget* parent) : QFrame(parent)
{
    setObjectName(QStringLiteral("Card"));
    auto* l = new QVBoxLayout(this);
    l->setContentsMargins(16, 14, 16, 14);
    l->setSpacing(2);
    m_label = new QLabel(label, this);
    m_label->setObjectName(QStringLiteral("TileLabel"));
    m_label->setWordWrap(true);
    m_value = new QLabel(value, this);
    m_value->setObjectName(QStringLiteral("TileValue"));
    m_value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_caption = new QLabel(this);
    m_caption->setObjectName(QStringLiteral("Hint"));
    m_caption->setWordWrap(true);
    m_caption->hide();
    l->addWidget(m_label);
    l->addWidget(m_value);
    l->addWidget(m_caption);
    l->addStretch();
    setMinimumWidth(150);
}

void StatTile::setValue(const QString& v, const QString& colorHex)
{
    m_value->setText(v);
    m_value->setStyleSheet(colorHex.isEmpty() ? QString() : QStringLiteral("color:%1;").arg(colorHex));
}

void StatTile::setCaption(const QString& c)
{
    m_caption->setText(c);
    m_caption->setVisible(!c.isEmpty());
}

namespace Ui {
QLabel* title(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("PageTitle"));
    return l;
}
QLabel* sectionTitle(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("SectionTitle"));
    return l;
}
QLabel* muted(const QString& text, QWidget* parent, bool wrap)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("Muted"));
    l->setWordWrap(wrap);
    return l;
}
QLabel* hint(const QString& text, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QStringLiteral("Hint"));
    l->setWordWrap(true);
    return l;
}
QFrame* banner(const QString& text, const QString& objectName, QWidget* parent)
{
    auto* f = new QFrame(parent);
    f->setObjectName(objectName);
    auto* l = new QHBoxLayout(f);
    l->setContentsMargins(14, 10, 14, 10);
    auto* lbl = new QLabel(text, f);
    lbl->setWordWrap(true);
    lbl->setTextFormat(Qt::RichText);
    lbl->setOpenExternalLinks(true);
    l->addWidget(lbl, 1);
    return f;
}
QPushButton* primary(const QString& text, QWidget* parent)
{
    auto* b = new QPushButton(text, parent);
    b->setObjectName(QStringLiteral("Primary"));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
QVBoxLayout* scaffold(QWidget* page, const QString& titleText, const QString& subtitle, bool scroll)
{
    page->setObjectName(QStringLiteral("PageRoot"));
    auto* outer = new QVBoxLayout(page);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto* header = new QWidget(page);
    auto* hl = new QVBoxLayout(header);
    hl->setContentsMargins(32, 26, 32, 12);
    hl->setSpacing(2);
    hl->addWidget(title(titleText, header));
    if (!subtitle.isEmpty()) {
        auto* s = new QLabel(subtitle, header);
        s->setObjectName(QStringLiteral("PageSubtitle"));
        s->setWordWrap(true);
        hl->addWidget(s);
    }
    outer->addWidget(header);

    QWidget* content = new QWidget(page);
    auto* cl = new QVBoxLayout(content);
    cl->setContentsMargins(32, 8, 32, 28);
    cl->setSpacing(16);
    if (scroll) {
        auto* sa = new QScrollArea(page);
        sa->setObjectName(QStringLiteral("PageScroll"));
        sa->setWidgetResizable(true);
        sa->setFrameShape(QFrame::NoFrame);
        sa->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        sa->setWidget(content);
        outer->addWidget(sa, 1);
    } else {
        outer->addWidget(content, 1);
    }
    return cl;
}

void clearLayout(QLayout* l)
{
    if (!l) return;
    while (QLayoutItem* i = l->takeAt(0)) {
        if (QWidget* w = i->widget()) w->deleteLater();
        if (QLayout* sub = i->layout()) clearLayout(sub);
        delete i;
    }
}

} // namespace Ui

} // namespace d2cm
