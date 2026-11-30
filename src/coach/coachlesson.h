#pragma once

// [AI-generated code: DJ Coach for the "nicofurfy/mixxx" personal fork]

#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QStringList>
#include <vector>

#include "preferences/configobject.h"

class ControlProxy;

/// A condition that is checked against live Mixxx controls while a lesson
/// step is active.
struct CoachCheck {
    enum class Type {
        Manual,  // user presses "Fatto"
        Equals,  // control == value
        Above,   // control > value
        Below,   // control < value
        Near,    // |control - value| <= tolerance
        Changed, // |control - baseline| >= delta (baseline = value at step start)
        Match,   // |control - control2| <= tolerance (both non-zero)
        All,     // every child is true
        Any,     // at least one child is true
        Hold,    // the single child is continuously true for `seconds`
    };

    Type type{Type::Manual};
    ConfigKey key;
    ConfigKey key2;
    double value{0.0};
    double tolerance{0.0};
    double delta{0.0};
    double seconds{0.0};
    std::vector<CoachCheck> children;

    static CoachCheck fromJson(const QJsonObject& obj);
    bool isManual() const {
        return type == Type::Manual;
    }
};

struct CoachStep {
    QString text;
    QString hint;
    QStringList highlight;
    CoachCheck check;
};

struct CoachLesson {
    QString id;
    QString title;
    QString summary;
    std::vector<CoachStep> steps;
};

/// Loads the lesson list from a JSON resource.
std::vector<CoachLesson> loadCoachLessons(const QString& path, QString* pError);

/// Evaluates CoachChecks against live control values.
/// Must live in the GUI thread.
class CoachEvaluator : public QObject {
    Q_OBJECT
  public:
    explicit CoachEvaluator(QObject* pParent = nullptr);

    /// Reads a control value; returns 0 if the control does not exist.
    double value(const ConfigKey& key);
    bool exists(const ConfigKey& key);

    /// Captures baselines for "changed" checks and resets "hold" timers.
    void begin(const CoachCheck& check);
    bool evaluate(const CoachCheck& check);

  private:
    ControlProxy* proxy(const ConfigKey& key);

    QHash<ConfigKey, ControlProxy*> m_proxies;
    QHash<const CoachCheck*, double> m_baselines;
    QHash<const CoachCheck*, QElapsedTimer> m_holdTimers;
};
