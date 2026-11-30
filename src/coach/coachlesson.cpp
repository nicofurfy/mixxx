// [AI-generated code: DJ Coach for the "nicofurfy/mixxx" personal fork]

#include "coach/coachlesson.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>

#include "control/controlproxy.h"
#include "moc_coachlesson.cpp"

namespace {

ConfigKey keyFrom(const QJsonObject& obj, const QString& groupField, const QString& keyField) {
    return ConfigKey(obj.value(groupField).toString(), obj.value(keyField).toString());
}

CoachCheck::Type typeFromString(const QString& type) {
    if (type == QLatin1String("equals")) {
        return CoachCheck::Type::Equals;
    } else if (type == QLatin1String("above")) {
        return CoachCheck::Type::Above;
    } else if (type == QLatin1String("below")) {
        return CoachCheck::Type::Below;
    } else if (type == QLatin1String("near")) {
        return CoachCheck::Type::Near;
    } else if (type == QLatin1String("changed")) {
        return CoachCheck::Type::Changed;
    } else if (type == QLatin1String("match")) {
        return CoachCheck::Type::Match;
    } else if (type == QLatin1String("all")) {
        return CoachCheck::Type::All;
    } else if (type == QLatin1String("any")) {
        return CoachCheck::Type::Any;
    } else if (type == QLatin1String("hold")) {
        return CoachCheck::Type::Hold;
    }
    return CoachCheck::Type::Manual;
}

} // namespace

CoachCheck CoachCheck::fromJson(const QJsonObject& obj) {
    CoachCheck check;
    check.type = typeFromString(obj.value(QStringLiteral("type")).toString());
    check.key = keyFrom(obj, QStringLiteral("group"), QStringLiteral("key"));
    check.key2 = keyFrom(obj, QStringLiteral("group2"), QStringLiteral("key2"));
    check.value = obj.value(QStringLiteral("value")).toDouble();
    check.tolerance = obj.value(QStringLiteral("tolerance")).toDouble(0.01);
    check.delta = obj.value(QStringLiteral("delta")).toDouble(0.1);
    check.seconds = obj.value(QStringLiteral("seconds")).toDouble(1.0);
    const QJsonArray children = obj.value(QStringLiteral("checks")).toArray();
    for (const auto& child : children) {
        check.children.push_back(CoachCheck::fromJson(child.toObject()));
    }
    if (obj.contains(QStringLiteral("check"))) {
        check.children.push_back(CoachCheck::fromJson(
                obj.value(QStringLiteral("check")).toObject()));
    }
    return check;
}

std::vector<CoachLesson> loadCoachLessons(const QString& path, QString* pError) {
    std::vector<CoachLesson> lessons;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (pError) {
            *pError = QStringLiteral("Impossibile aprire ") + path;
        }
        return lessons;
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (doc.isNull()) {
        if (pError) {
            *pError = parseError.errorString();
        }
        return lessons;
    }
    const QJsonArray lessonArray = doc.object().value(QStringLiteral("lessons")).toArray();
    for (const auto& lessonValue : lessonArray) {
        const QJsonObject lessonObj = lessonValue.toObject();
        CoachLesson lesson;
        lesson.id = lessonObj.value(QStringLiteral("id")).toString();
        lesson.title = lessonObj.value(QStringLiteral("title")).toString();
        lesson.summary = lessonObj.value(QStringLiteral("summary")).toString();
        const QJsonArray stepArray = lessonObj.value(QStringLiteral("steps")).toArray();
        for (const auto& stepValue : stepArray) {
            const QJsonObject stepObj = stepValue.toObject();
            CoachStep step;
            step.text = stepObj.value(QStringLiteral("text")).toString();
            step.hint = stepObj.value(QStringLiteral("hint")).toString();
            const QJsonArray highlight = stepObj.value(QStringLiteral("highlight")).toArray();
            for (const auto& id : highlight) {
                step.highlight.append(id.toString());
            }
            step.check = CoachCheck::fromJson(stepObj.value(QStringLiteral("check")).toObject());
            lesson.steps.push_back(std::move(step));
        }
        lessons.push_back(std::move(lesson));
    }
    return lessons;
}

CoachEvaluator::CoachEvaluator(QObject* pParent)
        : QObject(pParent) {
}

ControlProxy* CoachEvaluator::proxy(const ConfigKey& key) {
    if (!key.isValid()) {
        return nullptr;
    }
    ControlProxy* pProxy = m_proxies.value(key, nullptr);
    if (pProxy && pProxy->valid()) {
        return pProxy;
    }
    // (Re)try: the control may be created later, e.g. after a track load.
    delete pProxy;
    pProxy = new ControlProxy(key, this, ControlFlag::NoWarnIfMissing);
    m_proxies.insert(key, pProxy);
    return pProxy->valid() ? pProxy : nullptr;
}

double CoachEvaluator::value(const ConfigKey& key) {
    ControlProxy* pProxy = proxy(key);
    return pProxy ? pProxy->get() : 0.0;
}

bool CoachEvaluator::exists(const ConfigKey& key) {
    return proxy(key) != nullptr;
}

void CoachEvaluator::begin(const CoachCheck& check) {
    if (check.type == CoachCheck::Type::Changed) {
        m_baselines.insert(&check, value(check.key));
    }
    if (check.type == CoachCheck::Type::Hold) {
        m_holdTimers.remove(&check);
    }
    for (const auto& child : check.children) {
        begin(child);
    }
}

bool CoachEvaluator::evaluate(const CoachCheck& check) {
    switch (check.type) {
    case CoachCheck::Type::Manual:
        return false;
    case CoachCheck::Type::Equals:
        return exists(check.key) && std::abs(value(check.key) - check.value) < 0.0001;
    case CoachCheck::Type::Above:
        return exists(check.key) && value(check.key) > check.value;
    case CoachCheck::Type::Below:
        return exists(check.key) && value(check.key) < check.value;
    case CoachCheck::Type::Near:
        return exists(check.key) &&
                std::abs(value(check.key) - check.value) <= check.tolerance;
    case CoachCheck::Type::Changed: {
        if (!exists(check.key)) {
            return false;
        }
        if (!m_baselines.contains(&check)) {
            m_baselines.insert(&check, value(check.key));
            return false;
        }
        return std::abs(value(check.key) - m_baselines.value(&check)) >= check.delta;
    }
    case CoachCheck::Type::Match: {
        if (!exists(check.key) || !exists(check.key2)) {
            return false;
        }
        const double a = value(check.key);
        const double b = value(check.key2);
        return a > 0.0 && b > 0.0 && std::abs(a - b) <= check.tolerance;
    }
    case CoachCheck::Type::All:
        for (const auto& child : check.children) {
            if (!evaluate(child)) {
                return false;
            }
        }
        return !check.children.empty();
    case CoachCheck::Type::Any:
        for (const auto& child : check.children) {
            if (evaluate(child)) {
                return true;
            }
        }
        return false;
    case CoachCheck::Type::Hold: {
        if (check.children.empty() || !evaluate(check.children.front())) {
            m_holdTimers.remove(&check);
            return false;
        }
        auto it = m_holdTimers.find(&check);
        if (it == m_holdTimers.end()) {
            QElapsedTimer timer;
            timer.start();
            m_holdTimers.insert(&check, timer);
            return false;
        }
        return it->elapsed() >= static_cast<qint64>(check.seconds * 1000.0);
    }
    }
    return false;
}
