// [AI-generated code: DJ Coach for the "nicofurfy/mixxx" personal fork]

#include "coach/dlgdjcoach.h"

#include <QComboBox>
#include <QDomElement>
#include <QDomNodeList>
#include <QFile>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QSvgRenderer>
#include <QSvgWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <cmath>

#include "coach/coachaiclient.h"
#include "library/library.h"
#include "moc_dlgdjcoach.cpp"
#include "track/keyutils.h"

namespace {

const QString kConfigGroup = QStringLiteral("[DJCoach]");
const ConfigKey kCompletedKey(kConfigGroup, QStringLiteral("completed_lessons"));
const ConfigKey kLastLessonKey(kConfigGroup, QStringLiteral("last_lesson"));
const ConfigKey kApiKeyKey(kConfigGroup, QStringLiteral("anthropic_api_key"));
const ConfigKey kModelKey(kConfigGroup, QStringLiteral("anthropic_model"));

const QString kLessonsPath = QStringLiteral(":/coach/lessons_it.json");
const QString kControllerSvgPath = QStringLiteral(":/coach/starlight.svg");

const QString kAccentA = QStringLiteral("#19d3ef");
const QString kAccentB = QStringLiteral("#ff3dbb");
const QString kOk = QStringLiteral("#3ddc84");
const QString kWarn = QStringLiteral("#ffb02e");

const QString kDefaultModel = QStringLiteral("claude-haiku-5-5");

constexpr int kLessonTickMs = 100;
constexpr int kAssistantTickMs = 500;
constexpr int kStepSuccessDelayMs = 900;
constexpr int kMaxChatMessages = 16;

const char* kStyleSheet = R"(
QDialog { background-color: #0b0d12; color: #e6eaf2; }
QWidget { color: #e6eaf2; font-size: 13px; }
QTabWidget::pane { border: 1px solid #222734; border-radius: 8px; background: #11141a; top: -1px; }
QTabBar::tab { background: #151820; color: #9aa3b5; padding: 8px 18px; border: 1px solid #222734;
  border-bottom: none; border-top-left-radius: 8px; border-top-right-radius: 8px; margin-right: 2px; }
QTabBar::tab:selected { background: #11141a; color: #ffffff; border-top: 2px solid #19d3ef; }
QListWidget { background: #10131a; border: 1px solid #222734; border-radius: 8px; padding: 4px; outline: 0; }
QListWidget::item { padding: 8px 6px; border-radius: 6px; }
QListWidget::item:selected { background: #12586a; color: #ffffff; }
QListWidget::item:hover { background: #1b2130; }
QPushButton { background: #1c2029; border: 1px solid #2b3242; border-radius: 8px; padding: 7px 16px; color: #e6eaf2; }
QPushButton:hover { border-color: #19d3ef; }
QPushButton:disabled { color: #5b6478; border-color: #1c2029; }
QPushButton#Primary { background: #0f7f93; border-color: #19d3ef; color: #ffffff; font-weight: bold; }
QProgressBar { background: #151820; border: none; border-radius: 4px; height: 8px; text-align: center; color: transparent; }
QProgressBar::chunk { background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #19d3ef, stop:1 #ff3dbb); border-radius: 4px; }
QLineEdit, QComboBox, QTextBrowser { background: #151820; border: 1px solid #262b38; border-radius: 8px; padding: 6px 8px; color: #e6eaf2; }
QLineEdit:focus, QComboBox:focus { border-color: #19d3ef; }
QGroupBox { border: 1px solid #222734; border-radius: 8px; margin-top: 14px; padding: 10px; background: #151820; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #9aa3b5; font-weight: bold; }
QLabel#Title { font-size: 20px; font-weight: bold; color: #ffffff; }
QLabel#Summary { color: #9aa3b5; }
QLabel#StepText { font-size: 16px; color: #ffffff; background: #151820; border: 1px solid #222734; border-radius: 10px; padding: 14px; }
QLabel#Hint { color: #ffb02e; }
QLabel#Status { font-weight: bold; }
)";

QString esc(const QString& text) {
    return text.toHtmlEscaped();
}

} // namespace

DlgDjCoach::DlgDjCoach(QWidget* pParent,
        UserSettingsPointer pConfig,
        std::shared_ptr<Library> pLibrary)
        : QDialog(pParent),
          m_pConfig(std::move(pConfig)),
          m_pLibrary(std::move(pLibrary)),
          m_lessonIndex(-1),
          m_stepIndex(0),
          m_stepSucceeded(false),
          m_pEvaluator(new CoachEvaluator(this)),
          m_pAiClient(new CoachAiClient(this)) {
    setWindowTitle(tr("DJ Coach"));
    setWindowFlags(windowFlags() | Qt::Window | Qt::WindowMinMaxButtonsHint);
    setModal(false);
    setStyleSheet(QString::fromUtf8(kStyleSheet));
    resize(1100, 720);

    const QStringList completed =
            m_pConfig->getValueString(kCompletedKey).split(',', Qt::SkipEmptyParts);
    m_completedLessons = QSet<QString>(completed.begin(), completed.end());

    QFile svgFile(kControllerSvgPath);
    if (svgFile.open(QIODevice::ReadOnly)) {
        m_controllerDoc.setContent(&svgFile);
    }

    m_pTabs = new QTabWidget(this);
    m_pTabs->addTab(buildLessonsTab(), tr("Lezioni"));
    m_pTabs->addTab(buildAssistantTab(), tr("Assistente"));
    m_pTabs->addTab(buildChatTab(), tr("Chat AI"));

    auto* pLayout = new QVBoxLayout(this);
    pLayout->setContentsMargins(12, 12, 12, 12);
    pLayout->addWidget(m_pTabs);

    m_lessonTimer.setInterval(kLessonTickMs);
    connect(&m_lessonTimer, &QTimer::timeout, this, &DlgDjCoach::slotLessonTick);
    m_assistantTimer.setInterval(kAssistantTickMs);
    connect(&m_assistantTimer, &QTimer::timeout, this, &DlgDjCoach::slotAssistantTick);

    connect(m_pAiClient, &CoachAiClient::replyReady, this, &DlgDjCoach::slotChatReply);
    connect(m_pAiClient, &CoachAiClient::errorOccurred, this, &DlgDjCoach::slotChatError);

    loadLessons();
}

DlgDjCoach::~DlgDjCoach() = default;

void DlgDjCoach::showEvent(QShowEvent* pEvent) {
    QDialog::showEvent(pEvent);
    m_lessonTimer.start();
    m_assistantTimer.start();
    slotAssistantTick();
}

void DlgDjCoach::hideEvent(QHideEvent* pEvent) {
    m_lessonTimer.stop();
    m_assistantTimer.stop();
    QDialog::hideEvent(pEvent);
}

// ---------------------------------------------------------------- Lessons tab

QWidget* DlgDjCoach::buildLessonsTab() {
    auto* pTab = new QWidget(this);
    auto* pLayout = new QHBoxLayout(pTab);
    pLayout->setContentsMargins(12, 12, 12, 12);
    pLayout->setSpacing(14);

    m_pLessonList = new QListWidget(pTab);
    m_pLessonList->setMinimumWidth(260);
    m_pLessonList->setMaximumWidth(320);
    connect(m_pLessonList, &QListWidget::currentRowChanged, this, &DlgDjCoach::slotLessonSelected);
    pLayout->addWidget(m_pLessonList);

    auto* pRight = new QVBoxLayout();
    pRight->setSpacing(10);

    m_pLessonTitle = new QLabel(pTab);
    m_pLessonTitle->setObjectName(QStringLiteral("Title"));
    m_pLessonSummary = new QLabel(pTab);
    m_pLessonSummary->setObjectName(QStringLiteral("Summary"));
    m_pLessonSummary->setWordWrap(true);

    auto* pCounterRow = new QHBoxLayout();
    m_pStepCounter = new QLabel(pTab);
    m_pProgress = new QProgressBar(pTab);
    m_pProgress->setMaximumHeight(8);
    pCounterRow->addWidget(m_pStepCounter);
    pCounterRow->addWidget(m_pProgress, 1);

    m_pStepText = new QLabel(pTab);
    m_pStepText->setObjectName(QStringLiteral("StepText"));
    m_pStepText->setWordWrap(true);
    m_pStepText->setMinimumHeight(110);
    m_pStepText->setAlignment(Qt::AlignLeft | Qt::AlignTop);

    m_pStepHint = new QLabel(pTab);
    m_pStepHint->setObjectName(QStringLiteral("Hint"));
    m_pStepHint->setWordWrap(true);

    m_pStepStatus = new QLabel(pTab);
    m_pStepStatus->setObjectName(QStringLiteral("Status"));

    m_pControllerSvg = new QSvgWidget(pTab);
    m_pControllerSvg->setMinimumSize(450, 210);
    m_pControllerSvg->renderer()->setAspectRatioMode(Qt::KeepAspectRatio);

    auto* pButtons = new QHBoxLayout();
    m_pPrevButton = new QPushButton(tr("Indietro"), pTab);
    m_pRestartButton = new QPushButton(tr("Ricomincia lezione"), pTab);
    m_pNextButton = new QPushButton(tr("Fatto"), pTab);
    m_pNextButton->setObjectName(QStringLiteral("Primary"));
    connect(m_pPrevButton, &QPushButton::clicked, this, &DlgDjCoach::slotPreviousStep);
    connect(m_pRestartButton, &QPushButton::clicked, this, &DlgDjCoach::slotRestartLesson);
    connect(m_pNextButton, &QPushButton::clicked, this, &DlgDjCoach::slotNextStep);
    pButtons->addWidget(m_pPrevButton);
    pButtons->addWidget(m_pRestartButton);
    pButtons->addStretch(1);
    pButtons->addWidget(m_pNextButton);

    pRight->addWidget(m_pLessonTitle);
    pRight->addWidget(m_pLessonSummary);
    pRight->addLayout(pCounterRow);
    pRight->addWidget(m_pStepText);
    pRight->addWidget(m_pStepHint);
    pRight->addWidget(m_pStepStatus);
    pRight->addWidget(m_pControllerSvg, 1);
    pRight->addLayout(pButtons);
    pLayout->addLayout(pRight, 1);
    return pTab;
}

void DlgDjCoach::loadLessons() {
    QString error;
    m_lessons = loadCoachLessons(kLessonsPath, &error);
    if (m_lessons.empty()) {
        m_pLessonTitle->setText(tr("Lezioni non disponibili"));
        m_pStepText->setText(error);
        return;
    }
    refreshLessonList();

    // Resume from the last lesson, or the first one not completed yet.
    int row = 0;
    const QString lastLesson = m_pConfig->getValueString(kLastLessonKey);
    for (int i = 0; i < static_cast<int>(m_lessons.size()); ++i) {
        if (!lastLesson.isEmpty() && m_lessons[i].id == lastLesson) {
            row = i;
            break;
        }
        if (lastLesson.isEmpty() && !m_completedLessons.contains(m_lessons[i].id)) {
            row = i;
            break;
        }
    }
    m_pLessonList->setCurrentRow(row);
}

void DlgDjCoach::refreshLessonList() {
    const int current = m_pLessonList->currentRow();
    m_pLessonList->blockSignals(true);
    m_pLessonList->clear();
    for (const auto& lesson : m_lessons) {
        const bool done = m_completedLessons.contains(lesson.id);
        auto* pItem = new QListWidgetItem(
                (done ? QStringLiteral("\u2713  ") : QStringLiteral("     ")) + lesson.title);
        pItem->setToolTip(lesson.summary);
        if (done) {
            pItem->setForeground(QColor(kOk));
        }
        m_pLessonList->addItem(pItem);
    }
    m_pLessonList->setCurrentRow(current);
    m_pLessonList->blockSignals(false);
}

void DlgDjCoach::slotLessonSelected(int row) {
    if (row < 0 || row >= static_cast<int>(m_lessons.size())) {
        return;
    }
    m_lessonIndex = row;
    m_stepIndex = 0;
    m_pConfig->setValue(kLastLessonKey, m_lessons[row].id);
    startStep();
}

void DlgDjCoach::startStep() {
    if (m_lessonIndex < 0) {
        return;
    }
    const CoachLesson& lesson = m_lessons[m_lessonIndex];
    if (m_stepIndex < static_cast<int>(lesson.steps.size())) {
        m_pEvaluator->begin(lesson.steps[m_stepIndex].check);
    }
    m_stepSucceeded = false;
    showStep();
}

void DlgDjCoach::showStep() {
    const CoachLesson& lesson = m_lessons[m_lessonIndex];
    const int stepCount = static_cast<int>(lesson.steps.size());
    m_pLessonTitle->setText(lesson.title);
    m_pLessonSummary->setText(lesson.summary);
    m_pProgress->setRange(0, stepCount);

    if (m_stepIndex >= stepCount) {
        m_pStepCounter->setText(tr("Completata"));
        m_pProgress->setValue(stepCount);
        m_pStepText->setText(tr("Lezione completata! Scegli la prossima dall'elenco "
                                "oppure ripeti questa per fare pratica."));
        m_pStepHint->clear();
        m_pStepStatus->setText(QStringLiteral("<span style='color:%1'>\u2713 %2</span>")
                                       .arg(kOk, tr("Ottimo lavoro")));
        m_pNextButton->setText(tr("Prossima lezione"));
        m_pNextButton->setEnabled(m_lessonIndex + 1 < static_cast<int>(m_lessons.size()));
        m_pPrevButton->setEnabled(stepCount > 0);
        updateHighlight({});
        return;
    }

    const CoachStep& step = lesson.steps[m_stepIndex];
    m_pStepCounter->setText(tr("Passo %1 di %2").arg(m_stepIndex + 1).arg(stepCount));
    m_pProgress->setValue(m_stepIndex);
    m_pStepText->setText(step.text);
    m_pStepHint->setText(step.hint.isEmpty() ? QString() : tr("Suggerimento: ") + step.hint);
    m_pStepHint->setVisible(!step.hint.isEmpty());
    if (step.check.isManual()) {
        m_pStepStatus->setText(QStringLiteral("<span style='color:#9aa3b5'>%1</span>")
                                       .arg(tr("Quando hai finito premi \"Fatto\".")));
        m_pNextButton->setText(tr("Fatto"));
    } else {
        m_pStepStatus->setText(QStringLiteral("<span style='color:%1'>\u25CF %2</span>")
                                       .arg(kAccentA,
                                               tr("In attesa: fallo sulla Starlight o in "
                                                  "Mixxx, il Coach se ne accorge da solo.")));
        m_pNextButton->setText(tr("Salta"));
    }
    m_pNextButton->setEnabled(true);
    m_pPrevButton->setEnabled(m_stepIndex > 0);
    updateHighlight(step.highlight);
}

void DlgDjCoach::slotLessonTick() {
    if (m_lessonIndex < 0 || m_stepSucceeded) {
        return;
    }
    const CoachLesson& lesson = m_lessons[m_lessonIndex];
    if (m_stepIndex >= static_cast<int>(lesson.steps.size())) {
        return;
    }
    const CoachStep& step = lesson.steps[m_stepIndex];
    if (step.check.isManual()) {
        return;
    }
    if (m_pEvaluator->evaluate(step.check)) {
        m_stepSucceeded = true;
        m_pStepStatus->setText(QStringLiteral("<span style='color:%1'>\u2713 %2</span>")
                                       .arg(kOk, tr("Perfetto!")));
        QTimer::singleShot(kStepSuccessDelayMs, this, [this]() {
            if (m_stepSucceeded) {
                completeStep();
            }
        });
    }
}

void DlgDjCoach::completeStep() {
    const CoachLesson& lesson = m_lessons[m_lessonIndex];
    ++m_stepIndex;
    if (m_stepIndex >= static_cast<int>(lesson.steps.size())) {
        markLessonCompleted();
    }
    startStep();
}

void DlgDjCoach::markLessonCompleted() {
    m_completedLessons.insert(m_lessons[m_lessonIndex].id);
    QStringList ids(m_completedLessons.begin(), m_completedLessons.end());
    ids.sort();
    m_pConfig->setValue(kCompletedKey, ids.join(','));
    refreshLessonList();
}

void DlgDjCoach::slotNextStep() {
    if (m_lessonIndex < 0) {
        return;
    }
    const CoachLesson& lesson = m_lessons[m_lessonIndex];
    if (m_stepIndex >= static_cast<int>(lesson.steps.size())) {
        if (m_lessonIndex + 1 < static_cast<int>(m_lessons.size())) {
            m_pLessonList->setCurrentRow(m_lessonIndex + 1);
        }
        return;
    }
    m_stepSucceeded = false;
    completeStep();
}

void DlgDjCoach::slotPreviousStep() {
    if (m_lessonIndex < 0 || m_stepIndex <= 0) {
        return;
    }
    --m_stepIndex;
    startStep();
}

void DlgDjCoach::slotRestartLesson() {
    if (m_lessonIndex < 0) {
        return;
    }
    m_stepIndex = 0;
    startStep();
}

void DlgDjCoach::updateHighlight(const QStringList& ids) {
    if (m_controllerDoc.isNull()) {
        return;
    }
    QDomDocument doc = m_controllerDoc.cloneNode(true).toDocument();
    for (const QString& tag : {QStringLiteral("rect"), QStringLiteral("circle")}) {
        QDomNodeList nodes = doc.elementsByTagName(tag);
        for (int i = 0; i < nodes.size(); ++i) {
            QDomElement element = nodes.at(i).toElement();
            const QString id = element.attribute(QStringLiteral("id"));
            if (id.isEmpty() || !ids.contains(id)) {
                continue;
            }
            const QString color = id.endsWith(QStringLiteral("_R")) ? kAccentB : kAccentA;
            element.setAttribute(QStringLiteral("fill"), color);
            element.setAttribute(QStringLiteral("stroke"), QStringLiteral("#ffffff"));
            element.setAttribute(QStringLiteral("stroke-width"), QStringLiteral("3"));
        }
    }
    m_pControllerSvg->load(doc.toByteArray());
    m_pControllerSvg->renderer()->setAspectRatioMode(Qt::KeepAspectRatio);
}

// -------------------------------------------------------------- Assistant tab

QWidget* DlgDjCoach::buildAssistantTab() {
    auto* pTab = new QWidget(this);
    auto* pLayout = new QVBoxLayout(pTab);
    pLayout->setContentsMargins(12, 12, 12, 12);
    pLayout->setSpacing(12);

    auto* pDecks = new QHBoxLayout();
    for (int deck = 0; deck < 2; ++deck) {
        auto* pBox = new QGroupBox(deck == 0 ? tr("Deck 1") : tr("Deck 2"), pTab);
        auto* pBoxLayout = new QVBoxLayout(pBox);
        m_pDeckInfo[deck] = new QLabel(pBox);
        m_pDeckInfo[deck]->setTextFormat(Qt::RichText);
        m_pDeckInfo[deck]->setMinimumHeight(110);
        pBoxLayout->addWidget(m_pDeckInfo[deck]);
        auto* pSearch = new QPushButton(
                deck == 0 ? tr("Tracce compatibili con il deck 1") : tr("Tracce compatibili con il deck 2"),
                pBox);
        connect(pSearch, &QPushButton::clicked, this, [this, deck]() {
            searchCompatible(deck);
        });
        pBoxLayout->addWidget(pSearch);
        pDecks->addWidget(pBox);
    }
    pLayout->addLayout(pDecks);

    auto* pCompatBox = new QGroupBox(QStringLiteral("Compatibilit\u00E0 deck 1 / deck 2"), pTab);
    auto* pCompatLayout = new QVBoxLayout(pCompatBox);
    m_pCompatibility = new QLabel(pCompatBox);
    m_pCompatibility->setTextFormat(Qt::RichText);
    m_pCompatibility->setWordWrap(true);
    pCompatLayout->addWidget(m_pCompatibility);
    pLayout->addWidget(pCompatBox);

    auto* pTipsBox = new QGroupBox(tr("Consigli in tempo reale"), pTab);
    auto* pTipsLayout = new QVBoxLayout(pTipsBox);
    m_pTips = new QLabel(pTipsBox);
    m_pTips->setTextFormat(Qt::RichText);
    m_pTips->setWordWrap(true);
    m_pTips->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    pTipsLayout->addWidget(m_pTips);
    pLayout->addWidget(pTipsBox, 1);
    return pTab;
}

DlgDjCoach::DeckState DlgDjCoach::deckState(int deck) {
    const QString group = QStringLiteral("[Channel%1]").arg(deck + 1);
    DeckState state;
    state.loaded = m_pEvaluator->value(ConfigKey(group, QStringLiteral("track_loaded"))) > 0;
    state.playing = m_pEvaluator->value(ConfigKey(group, QStringLiteral("play"))) > 0;
    state.sync = m_pEvaluator->value(ConfigKey(group, QStringLiteral("sync_enabled"))) > 0;
    state.pfl = m_pEvaluator->value(ConfigKey(group, QStringLiteral("pfl"))) > 0;
    state.bpm = m_pEvaluator->value(ConfigKey(group, QStringLiteral("bpm")));
    state.rate = m_pEvaluator->value(ConfigKey(group, QStringLiteral("rate")));
    state.keyValue = m_pEvaluator->value(ConfigKey(group, QStringLiteral("key")));
    state.volume = m_pEvaluator->value(ConfigKey(group, QStringLiteral("volume")));
    const double duration = m_pEvaluator->value(ConfigKey(group, QStringLiteral("duration")));
    const double position = m_pEvaluator->value(ConfigKey(group, QStringLiteral("playposition")));
    state.remainingSec = std::max(0.0, duration * (1.0 - position));
    return state;
}

QString DlgDjCoach::keyText(double keyValue) const {
    const auto key = KeyUtils::keyFromNumericValue(keyValue);
    if (key == mixxx::track::io::key::INVALID) {
        return QStringLiteral("-");
    }
    return KeyUtils::keyToString(key, KeyUtils::KeyNotation::Lancelot);
}

bool DlgDjCoach::keysCompatible(double keyA, double keyB) const {
    const auto a = KeyUtils::keyFromNumericValue(keyA);
    const auto b = KeyUtils::keyFromNumericValue(keyB);
    if (a == mixxx::track::io::key::INVALID || b == mixxx::track::io::key::INVALID) {
        return false;
    }
    return KeyUtils::getCompatibleKeys(a).contains(b);
}

void DlgDjCoach::slotAssistantTick() {
    if (!isVisible()) {
        return;
    }
    const DeckState decks[2] = {deckState(0), deckState(1)};
    const QString accents[2] = {kAccentA, kAccentB};

    for (int i = 0; i < 2; ++i) {
        const DeckState& d = decks[i];
        if (!d.loaded) {
            m_pDeckInfo[i]->setText(QStringLiteral("<span style='color:#5b6478'>%1</span>")
                                            .arg(tr("Nessuna traccia caricata")));
            continue;
        }
        const int remaining = static_cast<int>(d.remainingSec);
        m_pDeckInfo[i]->setText(
                QStringLiteral("<div style='font-size:26px;font-weight:bold;color:%1'>%2 "
                               "<span style='font-size:13px'>BPM</span></div>"
                               "<div>%3: <b style='color:%1'>%4</b> &nbsp; %5: %6%7</div>"
                               "<div>%8: %9:%10 &nbsp; %11</div>")
                        .arg(accents[i],
                                QString::number(d.bpm, 'f', 1),
                                QStringLiteral("Tonalit\u00E0"),
                                keyText(d.keyValue),
                                tr("Pitch"),
                                d.rate >= 0 ? QStringLiteral("+") : QString(),
                                QString::number(d.rate * 100.0, 'f', 1) + QStringLiteral("%"),
                                tr("Rimane"),
                                QString::number(remaining / 60))
                        .arg(remaining % 60, 2, 10, QChar('0'))
                        .arg((d.playing ? QStringLiteral("\u25B6 in riproduzione") : QStringLiteral("\u23F8 in pausa")) +
                                (d.sync ? QStringLiteral(" \u00B7 SYNC") : QString()) +
                                (d.pfl ? QStringLiteral(" \u00B7 in cuffia") : QString())));
    }

    // Compatibility
    if (decks[0].loaded && decks[1].loaded && decks[0].bpm > 0 && decks[1].bpm > 0) {
        const double diffPct = std::abs(decks[0].bpm - decks[1].bpm) / decks[0].bpm * 100.0;
        const bool bpmOk = diffPct < 0.3;
        const bool keyOk = keysCompatible(decks[0].keyValue, decks[1].keyValue);
        m_pCompatibility->setText(
                QStringLiteral("<span style='color:%1'>%2</span> &nbsp;&nbsp; "
                               "<span style='color:%3'>%4</span>")
                        .arg(bpmOk ? kOk : kWarn,
                                bpmOk ? QStringLiteral("\u2713 BPM allineati")
                                      : QStringLiteral("\u2717 BPM diversi del %1%")
                                                .arg(QString::number(diffPct, 'f', 1)),
                                keyOk ? kOk : kWarn,
                                keyOk ? QStringLiteral("\u2713 Tonalit\u00E0 compatibili (%1 / %2)")
                                                .arg(keyText(decks[0].keyValue),
                                                        keyText(decks[1].keyValue))
                                      : QStringLiteral("\u26A0 Tonalit\u00E0 poco compatibili (%1 / %2)")
                                                .arg(keyText(decks[0].keyValue),
                                                        keyText(decks[1].keyValue))));
    } else {
        m_pCompatibility->setText(QStringLiteral("<span style='color:#5b6478'>%1</span>")
                                          .arg(tr("Carica una traccia su entrambi i deck.")));
    }

    // Live tips
    QStringList tips;
    if (m_pEvaluator->value(ConfigKey(QStringLiteral("[Main]"), QStringLiteral("peak_indicator"))) > 0) {
        tips << QStringLiteral("<span style='color:#ff3b3b'>\u25CF %1</span>")
                        .arg(tr("Stai andando in rosso: abbassa VOLUME o MASTER, il suono "
                                "si distorce."));
    }
    for (int i = 0; i < 2; ++i) {
        const QString group = QStringLiteral("[Channel%1]").arg(i + 1);
        if (decks[i].playing &&
                m_pEvaluator->value(ConfigKey(group, QStringLiteral("peak_indicator"))) > 0) {
            tips << QStringLiteral("<span style='color:#ff3b3b'>\u25CF %1</span>")
                            .arg(tr("Il deck %1 satura: abbassa il suo VOLUME.")
                                            .arg(i + 1));
        }
    }
    const int other[2] = {1, 0};
    for (int i = 0; i < 2; ++i) {
        const DeckState& d = decks[i];
        const DeckState& o = decks[other[i]];
        const QString name = QString::number(i + 1);
        const QString otherName = QString::number(other[i] + 1);
        if (d.playing && d.remainingSec > 0 && d.remainingSec < 45) {
            if (!o.loaded) {
                tips << QStringLiteral("<span style='color:%1'>\u25CF %2</span>")
                                .arg(kWarn,
                                        tr("Il deck %1 finisce tra %2 s: carica la "
                                           "prossima traccia sul deck %3.")
                                                .arg(name)
                                                .arg(static_cast<int>(d.remainingSec))
                                                .arg(otherName));
            } else if (!o.playing) {
                tips << QStringLiteral("<span style='color:%1'>\u25CF %2</span>")
                                .arg(kWarn,
                                        tr("Il deck %1 finisce tra %2 s: prepara la "
                                           "transizione verso %3.")
                                                .arg(name)
                                                .arg(static_cast<int>(d.remainingSec))
                                                .arg(otherName));
            }
        }
        if (d.playing && o.loaded && !o.playing && !o.pfl) {
            tips << QStringLiteral("\u25CF %1").arg(
                    tr("Premi CUFFIA sul deck %1 per preparare la traccia senza che il "
                       "pubblico la senta.")
                            .arg(otherName));
        }
    }
    if (decks[0].playing && decks[1].playing && decks[0].bpm > 0 && decks[1].bpm > 0) {
        const double diff = decks[1].bpm - decks[0].bpm;
        if (std::abs(diff) > 0.3 && !decks[0].sync && !decks[1].sync) {
            tips << QStringLiteral("<span style='color:%1'>\u25CF %2</span>")
                            .arg(kWarn,
                                    tr("I BPM non coincidono (deck 1: %1, deck 2: %2): %3 il fader "
                                       "TEMPO del deck 2 oppure premi SYNC.")
                                            .arg(QString::number(decks[0].bpm, 'f', 1),
                                                    QString::number(decks[1].bpm, 'f', 1),
                                                    diff > 0 ? tr("abbassa") : tr("alza")));
        }
    }
    if (tips.isEmpty()) {
        tips << QStringLiteral("<span style='color:%1'>\u2713 %2</span>")
                        .arg(kOk, QStringLiteral("Tutto a posto. Continua cos\u00EC!"));
    }
    m_pTips->setText(tips.join(QStringLiteral("<br><br>")));
}

void DlgDjCoach::searchCompatible(int deck) {
    const DeckState d = deckState(deck);
    if (!d.loaded || !m_pLibrary) {
        return;
    }
    QStringList terms;
    if (d.bpm > 0) {
        terms << QStringLiteral("~bpm:%1").arg(QString::number(d.bpm, 'f', 1));
    }
    const QString key = keyText(d.keyValue);
    if (key != QStringLiteral("-")) {
        terms << QStringLiteral("~key:%1").arg(key);
    }
    if (!terms.isEmpty()) {
        m_pLibrary->searchTracksInCollection(terms.join(' '));
    }
}

// ------------------------------------------------------------------- Chat tab

QWidget* DlgDjCoach::buildChatTab() {
    auto* pTab = new QWidget(this);
    auto* pLayout = new QVBoxLayout(pTab);
    pLayout->setContentsMargins(12, 12, 12, 12);
    pLayout->setSpacing(10);

    auto* pSettings = new QGroupBox(tr("Impostazioni"), pTab);
    auto* pForm = new QFormLayout(pSettings);
    m_pApiKeyEdit = new QLineEdit(pSettings);
    m_pApiKeyEdit->setEchoMode(QLineEdit::Password);
    m_pApiKeyEdit->setPlaceholderText(tr("sk-ant-... (da console.anthropic.com)"));
    m_pApiKeyEdit->setText(m_pConfig->getValueString(kApiKeyKey));
    m_pModelCombo = new QComboBox(pSettings);
    m_pModelCombo->setEditable(true);
    m_pModelCombo->addItems({QStringLiteral("claude-haiku-5-5"),
            QStringLiteral("claude-sonnet-5-5"),
            QStringLiteral("claude-opus-5-5")});
    const QString model = m_pConfig->getValueString(kModelKey);
    m_pModelCombo->setCurrentText(model.isEmpty() ? kDefaultModel : model);
    auto* pSave = new QPushButton(tr("Salva"), pSettings);
    connect(pSave, &QPushButton::clicked, this, &DlgDjCoach::slotSaveAiSettings);
    pForm->addRow(tr("Chiave API"), m_pApiKeyEdit);
    pForm->addRow(tr("Modello"), m_pModelCombo);
    pForm->addRow(QString(), pSave);
    auto* pNote = new QLabel(QStringLiteral("La chat \u00E8 opzionale e a pagamento a consumo sul tuo account "
                                "Anthropic. Il Coach invia all'AI solo lo stato dei deck "
                                "(BPM, tonalit\u00E0, titolo lezione) e le tue domande."),
            pSettings);
    pNote->setObjectName(QStringLiteral("Summary"));
    pNote->setWordWrap(true);
    pForm->addRow(pNote);
    pLayout->addWidget(pSettings);

    m_pChatView = new QTextBrowser(pTab);
    m_pChatView->setOpenExternalLinks(true);
    pLayout->addWidget(m_pChatView, 1);

    auto* pInputRow = new QHBoxLayout();
    m_pChatInput = new QLineEdit(pTab);
    m_pChatInput->setPlaceholderText(
            tr("Chiedi qualcosa, es. \"Come faccio una transizione su un drop?\""));
    m_pChatSend = new QPushButton(tr("Invia"), pTab);
    m_pChatSend->setObjectName(QStringLiteral("Primary"));
    connect(m_pChatSend, &QPushButton::clicked, this, &DlgDjCoach::slotSendChat);
    connect(m_pChatInput, &QLineEdit::returnPressed, this, &DlgDjCoach::slotSendChat);
    pInputRow->addWidget(m_pChatInput, 1);
    pInputRow->addWidget(m_pChatSend);
    pLayout->addLayout(pInputRow);

    appendChat(tr("Coach"),
            tr("Ciao! Sono il tuo coach DJ. Vedo cosa succede sui deck: chiedimi "
               "qualsiasi cosa su mixaggio, transizioni o sulla Starlight."),
            kAccentA);
    return pTab;
}

void DlgDjCoach::slotSaveAiSettings() {
    m_pConfig->setValue(kApiKeyKey, m_pApiKeyEdit->text().trimmed());
    m_pConfig->setValue(kModelKey, m_pModelCombo->currentText().trimmed());
    appendChat(tr("Coach"), tr("Impostazioni salvate."), kOk);
}

QString DlgDjCoach::liveContext() {
    QStringList lines;
    for (int i = 0; i < 2; ++i) {
        const DeckState d = deckState(i);
        const QString name = i == 0 ? QStringLiteral("Deck 1") : QStringLiteral("Deck 2");
        if (!d.loaded) {
            lines << name + QStringLiteral(": nessuna traccia");
            continue;
        }
        lines << QStringLiteral("%1: %2 BPM, tonalit\u00E0 %3, pitch %4%, %5, %6, volume %7%, "
                                "restano %8 s")
                         .arg(name,
                                 QString::number(d.bpm, 'f', 1),
                                 keyText(d.keyValue),
                                 QString::number(d.rate * 100.0, 'f', 1),
                                 d.playing ? QStringLiteral("in riproduzione")
                                           : QStringLiteral("in pausa"),
                                 d.sync ? QStringLiteral("SYNC attivo")
                                        : QStringLiteral("SYNC spento"),
                                 QString::number(static_cast<int>(d.volume * 100)),
                                 QString::number(static_cast<int>(d.remainingSec)));
    }
    lines << QStringLiteral("Crossfader: %1 (-1 = tutto A, +1 = tutto B)")
                     .arg(QString::number(m_pEvaluator->value(ConfigKey(
                                                  QStringLiteral("[Master]"),
                                                  QStringLiteral("crossfader"))),
                             'f',
                             2));
    if (m_lessonIndex >= 0) {
        const CoachLesson& lesson = m_lessons[m_lessonIndex];
        lines << QStringLiteral("Lezione in corso: %1").arg(lesson.title);
        if (m_stepIndex < static_cast<int>(lesson.steps.size())) {
            lines << QStringLiteral("Passo attuale: %1").arg(lesson.steps[m_stepIndex].text);
        }
    }
    QStringList done(m_completedLessons.begin(), m_completedLessons.end());
    lines << QStringLiteral("Lezioni completate: %1").arg(done.isEmpty() ? QStringLiteral("nessuna") : done.join(", "));
    return lines.join('\n');
}

void DlgDjCoach::slotSendChat() {
    const QString question = m_pChatInput->text().trimmed();
    if (question.isEmpty() || m_pAiClient->isBusy()) {
        return;
    }
    QString apiKey = m_pApiKeyEdit->text().trimmed();
    if (apiKey.isEmpty()) {
        apiKey = m_pConfig->getValueString(kApiKeyKey);
    }
    m_pChatInput->clear();
    appendChat(tr("Tu"), question, kAccentB);

    QJsonObject userMessage;
    userMessage.insert(QStringLiteral("role"), QStringLiteral("user"));
    userMessage.insert(QStringLiteral("content"), question);
    m_chatHistory.append(userMessage);
    while (m_chatHistory.size() > kMaxChatMessages) {
        m_chatHistory.removeFirst();
    }
    // The API requires the conversation to start with a user message.
    while (!m_chatHistory.isEmpty() &&
            m_chatHistory.first().toObject().value(QStringLiteral("role")).toString() !=
                    QLatin1String("user")) {
        m_chatHistory.removeFirst();
    }

    const QString systemPrompt =
            QStringLiteral(
                    "Sei un insegnante DJ paziente e pratico, integrato nel software "
                    "Mixxx. L'utente \u00E8 un principiante e usa il controller Hercules "
                    "DJControl Starlight. Deck 1 a sinistra, deck 2 a destra; per ogni deck: "
                    "fader TEMPO sul bordo esterno, jog wheel touch (FWD+/REV-), "
                    "pulsanti SYNC, CUE, PLAY in basso, pulsante cuffia (CUFFIA, pre-ascolto), "
                    "pulsanti modalit\u00E0 HOT CUE (SHIFT = FX) e LOOP (SHIFT = SAMPLER), "
                    "4 pad 2x2 (Loop: 1, 2, 4, 8 battute). Al centro: manopola VOLUME e "
                    "manopola BASS/FILTER per deck (un pulsante BASS/FILTER in alto le "
                    "commuta tra EQ bassi e filtro), crossfader, manopole MASTER e "
                    "HEADPHONES, pulsanti SHIFT e VINYL (jog: scratch o nudge). "
                    "SHIFT+CUE torna all'inizio, SHIFT+pad cancella hotcue, "
                    "SHIFT+BASS/FILTER regola l'intensit\u00E0 degli effetti. "
                    "Rispondi sempre in italiano, in modo breve e diretto, con passi "
                    "concreti riferiti ai comandi della Starlight. Se la domanda "
                    "riguarda lo stato attuale usa questi dati in tempo reale:\n") +
            liveContext();

    m_pChatSend->setEnabled(false);
    m_pChatSend->setText(tr("..."));
    m_pAiClient->ask(apiKey,
            m_pModelCombo->currentText().isEmpty() ? kDefaultModel
                                                   : m_pModelCombo->currentText(),
            systemPrompt,
            m_chatHistory);
}

void DlgDjCoach::slotChatReply(const QString& text) {
    QJsonObject assistantMessage;
    assistantMessage.insert(QStringLiteral("role"), QStringLiteral("assistant"));
    assistantMessage.insert(QStringLiteral("content"), text);
    m_chatHistory.append(assistantMessage);
    appendChat(tr("Coach"), text, kAccentA);
    m_pChatSend->setEnabled(true);
    m_pChatSend->setText(tr("Invia"));
}

void DlgDjCoach::slotChatError(const QString& message) {
    // Drop the unanswered question so the history stays user/assistant alternating.
    if (!m_chatHistory.isEmpty() &&
            m_chatHistory.last().toObject().value(QStringLiteral("role")).toString() ==
                    QLatin1String("user")) {
        m_chatHistory.removeLast();
    }
    appendChat(tr("Errore"), message, QStringLiteral("#ff3b3b"));
    m_pChatSend->setEnabled(true);
    m_pChatSend->setText(tr("Invia"));
}

void DlgDjCoach::appendChat(const QString& who, const QString& text, const QString& color) {
    QString body = esc(text);
    body.replace('\n', QStringLiteral("<br>"));
    m_pChatView->append(QStringLiteral("<p><b style='color:%1'>%2</b><br>%3</p>")
                                .arg(color, esc(who), body));
    m_pChatView->verticalScrollBar()->setValue(m_pChatView->verticalScrollBar()->maximum());
}
