#pragma once

// [AI-generated code: DJ Coach for the "nicofurfy/mixxx" personal fork]

#include <QDialog>
#include <QDomDocument>
#include <QJsonArray>
#include <QSet>
#include <QTimer>
#include <memory>
#include <vector>

#include "coach/coachlesson.h"
#include "preferences/usersettings.h"

class CoachAiClient;
class Library;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QProgressBar;
class QPushButton;
class QSvgWidget;
class QTabWidget;
class QTextBrowser;

/// "DJ Coach": step-by-step lessons for the Hercules DJControl Starlight,
/// a live mixing assistant and an optional AI chat.
class DlgDjCoach : public QDialog {
    Q_OBJECT
  public:
    DlgDjCoach(QWidget* pParent,
            UserSettingsPointer pConfig,
            std::shared_ptr<Library> pLibrary);
    ~DlgDjCoach() override;

  protected:
    void showEvent(QShowEvent* pEvent) override;
    void hideEvent(QHideEvent* pEvent) override;

  private slots:
    void slotLessonSelected(int row);
    void slotLessonTick();
    void slotAssistantTick();
    void slotNextStep();
    void slotPreviousStep();
    void slotRestartLesson();
    void slotSendChat();
    void slotChatReply(const QString& text);
    void slotChatError(const QString& message);
    void slotSaveAiSettings();

  private:
    struct DeckState {
        bool loaded{false};
        bool playing{false};
        bool sync{false};
        bool pfl{false};
        double bpm{0.0};
        double rate{0.0};
        double keyValue{0.0};
        double remainingSec{0.0};
        double volume{0.0};
    };

    QWidget* buildLessonsTab();
    QWidget* buildAssistantTab();
    QWidget* buildChatTab();

    void loadLessons();
    void refreshLessonList();
    void showStep();
    void startStep();
    void completeStep();
    void markLessonCompleted();
    void updateHighlight(const QStringList& ids);

    DeckState deckState(int deck);
    QString keyText(double keyValue) const;
    bool keysCompatible(double keyA, double keyB) const;
    void searchCompatible(int deck);
    QString liveContext();
    void appendChat(const QString& who, const QString& text, const QString& color);

    UserSettingsPointer m_pConfig;
    std::shared_ptr<Library> m_pLibrary;

    std::vector<CoachLesson> m_lessons;
    QSet<QString> m_completedLessons;
    int m_lessonIndex;
    int m_stepIndex;
    bool m_stepSucceeded;

    CoachEvaluator* m_pEvaluator;
    QTimer m_lessonTimer;
    QTimer m_assistantTimer;

    // Lessons tab
    QTabWidget* m_pTabs;
    QListWidget* m_pLessonList;
    QLabel* m_pLessonTitle;
    QLabel* m_pLessonSummary;
    QLabel* m_pStepCounter;
    QProgressBar* m_pProgress;
    QLabel* m_pStepText;
    QLabel* m_pStepHint;
    QLabel* m_pStepStatus;
    QPushButton* m_pPrevButton;
    QPushButton* m_pNextButton;
    QPushButton* m_pRestartButton;
    QSvgWidget* m_pControllerSvg;
    QDomDocument m_controllerDoc;

    // Assistant tab
    QLabel* m_pDeckInfo[2];
    QLabel* m_pCompatibility;
    QLabel* m_pTips;

    // Chat tab
    CoachAiClient* m_pAiClient;
    QJsonArray m_chatHistory;
    QTextBrowser* m_pChatView;
    QLineEdit* m_pChatInput;
    QPushButton* m_pChatSend;
    QLineEdit* m_pApiKeyEdit;
    QComboBox* m_pModelCombo;
};
