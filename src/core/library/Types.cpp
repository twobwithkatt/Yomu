#include "Types.h"

#include <QDateTime>
#include <QJsonValue>
#include <QUuid>
#include <cmath>

namespace yomu {

namespace {
bool fuzzyEq(double a, double b) { return std::abs(a - b) < 1e-9; }
qint64 toMs(const QJsonValue &v) { return qint64(v.toDouble()); }
} // namespace

qint64 nowMs() { return QDateTime::currentMSecsSinceEpoch(); }

QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces); }

QJsonObject Locator::toJson() const
{
    return {{QStringLiteral("spine"), spine},
            {QStringLiteral("offset"), charOffset},
            {QStringLiteral("progression"), progression}};
}

Locator Locator::fromJson(const QJsonObject &o)
{
    Locator l;
    l.spine = qMax(0, o.value(QStringLiteral("spine")).toInt());
    l.charOffset = qMax(0, o.value(QStringLiteral("offset")).toInt());
    l.progression = qBound(0.0, o.value(QStringLiteral("progression")).toDouble(), 1.0);
    return l;
}

bool Locator::operator==(const Locator &o) const
{
    return spine == o.spine && charOffset == o.charOffset && fuzzyEq(progression, o.progression);
}

QJsonObject ReadingProgress::toJson() const
{
    return {{QStringLiteral("locator"), locator.toJson()},
            {QStringLiteral("percent"), percent},
            {QStringLiteral("updatedAt"), double(updatedAt)},
            {QStringLiteral("device"), device}};
}

ReadingProgress ReadingProgress::fromJson(const QString &bookKey, const QJsonObject &o)
{
    ReadingProgress p;
    p.bookKey = bookKey;
    p.locator = Locator::fromJson(o.value(QStringLiteral("locator")).toObject());
    p.percent = qBound(0.0, o.value(QStringLiteral("percent")).toDouble(), 1.0);
    p.updatedAt = toMs(o.value(QStringLiteral("updatedAt")));
    p.device = o.value(QStringLiteral("device")).toString();
    return p;
}

bool ReadingProgress::operator==(const ReadingProgress &o) const
{
    return bookKey == o.bookKey && locator == o.locator && fuzzyEq(percent, o.percent) && updatedAt == o.updatedAt
        && device == o.device;
}

QJsonObject Bookmark::toJson() const
{
    QJsonObject o{{QStringLiteral("id"), id},
                  {QStringLiteral("locator"), locator.toJson()},
                  {QStringLiteral("label"), label},
                  {QStringLiteral("percent"), percent},
                  {QStringLiteral("createdAt"), double(createdAt)},
                  {QStringLiteral("updatedAt"), double(updatedAt)}};
    if (deleted)
        o.insert(QStringLiteral("deleted"), true);
    return o;
}

Bookmark Bookmark::fromJson(const QString &bookKey, const QJsonObject &o)
{
    Bookmark b;
    b.id = o.value(QStringLiteral("id")).toString();
    b.bookKey = bookKey;
    b.locator = Locator::fromJson(o.value(QStringLiteral("locator")).toObject());
    b.label = o.value(QStringLiteral("label")).toString();
    b.percent = qBound(0.0, o.value(QStringLiteral("percent")).toDouble(), 1.0);
    b.createdAt = toMs(o.value(QStringLiteral("createdAt")));
    b.updatedAt = toMs(o.value(QStringLiteral("updatedAt")));
    b.deleted = o.value(QStringLiteral("deleted")).toBool();
    return b;
}

bool Bookmark::operator==(const Bookmark &o) const
{
    return id == o.id && bookKey == o.bookKey && locator == o.locator && label == o.label && fuzzyEq(percent, o.percent)
        && createdAt == o.createdAt && updatedAt == o.updatedAt && deleted == o.deleted;
}

QJsonObject Highlight::toJson() const
{
    QJsonObject o{{QStringLiteral("id"), id},
                  {QStringLiteral("spine"), spine},
                  {QStringLiteral("start"), start},
                  {QStringLiteral("end"), end},
                  {QStringLiteral("text"), text},
                  {QStringLiteral("color"), color},
                  {QStringLiteral("note"), note},
                  {QStringLiteral("createdAt"), double(createdAt)},
                  {QStringLiteral("updatedAt"), double(updatedAt)}};
    if (deleted)
        o.insert(QStringLiteral("deleted"), true);
    return o;
}

Highlight Highlight::fromJson(const QString &bookKey, const QJsonObject &o)
{
    Highlight h;
    h.id = o.value(QStringLiteral("id")).toString();
    h.bookKey = bookKey;
    h.spine = qMax(0, o.value(QStringLiteral("spine")).toInt());
    h.start = qMax(0, o.value(QStringLiteral("start")).toInt());
    h.end = qMax(h.start, o.value(QStringLiteral("end")).toInt());
    h.text = o.value(QStringLiteral("text")).toString();
    h.color = o.value(QStringLiteral("color")).toString(QStringLiteral("yellow"));
    h.note = o.value(QStringLiteral("note")).toString();
    h.createdAt = toMs(o.value(QStringLiteral("createdAt")));
    h.updatedAt = toMs(o.value(QStringLiteral("updatedAt")));
    h.deleted = o.value(QStringLiteral("deleted")).toBool();
    return h;
}

} // namespace yomu
