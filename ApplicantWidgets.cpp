#include "ApplicantWidgets.h"
#include "DatabaseManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QRadioButton>
#include <QMessageBox>
#include <QInputDialog>
#include <QHeaderView>
#include <QSqlQuery>
#include <QDateTime>

// ==================== ExamTab ====================

ExamTab::ExamTab(int userId, const QString& userLogin, int specialtyId, QWidget *parent)
    : QWidget(parent), m_userId(userId), m_userLogin(userLogin), m_specialtyId(specialtyId) {

    auto *mainLayout = new QVBoxLayout(this);
    stack = new QStackedWidget(this);

    // Страница 0: Старт экзамена
    auto *startPage = new QWidget(this);
    auto *startLayout = new QVBoxLayout(startPage);

    QString specName = "Не указана";
    QSqlQuery qSpec;
    qSpec.prepare("SELECT code, name FROM specialties WHERE id = :id");
    qSpec.bindValue(":id", m_specialtyId);
    if (qSpec.exec() && qSpec.next()) {
        specName = qSpec.value(0).toString() + " — " + qSpec.value(1).toString();
    }

    auto *infoLabel = new QLabel(
        QString("<h3>Вступительный экзамен</h3>"
                "<p>Специальность: <b>%1</b></p>"
                "<p>Время на выполнение: <b>10 минут</b>.<br>"
                "Тестовая часть проверяется автоматически, открытые задачи — экзаменатором.</p>")
            .arg(specName), startPage);
    infoLabel->setAlignment(Qt::AlignCenter);

    auto *startBtn = new QPushButton("Начать экзамен", startPage);
    startBtn->setMinimumSize(200, 45);
    connect(startBtn, &QPushButton::clicked, this, &ExamTab::startExam);

    startLayout->addStretch();
    startLayout->addWidget(infoLabel);
    startLayout->addSpacing(15);
    startLayout->addWidget(startBtn, 0, Qt::AlignCenter);
    startLayout->addStretch();

    // Страница 1: Процесс сдачи
    auto *examPage = new QWidget(this);
    auto *examLayout = new QVBoxLayout(examPage);

    auto *topBar = new QHBoxLayout();
    timerLabel = new QLabel("Осталось времени: 10:00", examPage);
    timerLabel->setStyleSheet("font-size: 16px; font-weight: bold; color: #b71c1c;");

    auto *finishBtn = new QPushButton("Завершить экзамен", examPage);
    finishBtn->setMinimumHeight(35);
    connect(finishBtn, &QPushButton::clicked, this, &ExamTab::finishExam);

    topBar->addWidget(timerLabel);
    topBar->addStretch();
    topBar->addWidget(finishBtn);

    scrollArea = new QScrollArea(examPage);
    scrollArea->setWidgetResizable(true);

    examLayout->addLayout(topBar);
    examLayout->addWidget(scrollArea);

    stack->addWidget(startPage); // 0
    stack->addWidget(examPage);  // 1
    mainLayout->addWidget(stack);

    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &ExamTab::updateTimer);
}

void ExamTab::startExam() {
    currentQuestions.clear();

    QSqlQuery query;
    query.prepare("SELECT id, type, text, opt_a, opt_b, opt_c, opt_d, correct_opt, max_score "
                  "FROM questions WHERE specialty_id = :sid ORDER BY RANDOM() LIMIT 10");
    query.bindValue(":sid", m_specialtyId);

    if (!query.exec()) {
        QMessageBox::critical(this, "Ошибка", "Не удалось загрузить вопросы из БД.");
        return;
    }

    auto *container = new QWidget();
    auto *containerLayout = new QVBoxLayout(container);

    int num = 1;
    while (query.next()) {
        QuestionItem item;
        item.id = query.value(0).toInt();
        item.type = query.value(1).toString();
        item.text = query.value(2).toString();
        item.correctOpt = query.value(7).toString();
        item.maxScore = query.value(8).toInt();

        auto *box = new QGroupBox(QString("Задание №%1 (макс. баллов: %2)").arg(num++).arg(item.maxScore), container);
        auto *boxLayout = new QVBoxLayout(box);

        auto *qText = new QLabel(item.text, box);
        qText->setWordWrap(true);
        qText->setStyleSheet("font-weight: bold;");
        boxLayout->addWidget(qText);

        if (item.type == "test") {
            item.radioGroup = new QButtonGroup(box);
            QStringList opts = {
                query.value(3).toString(),
                query.value(4).toString(),
                query.value(5).toString(),
                query.value(6).toString()
            };
            QStringList letters = {"A", "B", "C", "D"};
            for (int i = 0; i < 4; ++i) {
                if (!opts[i].isEmpty()) {
                    auto *rb = new QRadioButton(letters[i] + ") " + opts[i], box);
                    item.radioGroup->addButton(rb, i);
                    boxLayout->addWidget(rb);
                }
            }
        } else {
            item.openEdit = new QTextEdit(box);
            item.openEdit->setPlaceholderText("Введите ваш ответ или решение задачи...");
            item.openEdit->setMaximumHeight(120);
            boxLayout->addWidget(item.openEdit);
        }

        containerLayout->addWidget(box);
        currentQuestions.append(item);
    }

    if (currentQuestions.isEmpty()) {
        delete container;
        QMessageBox::warning(this, "Нет заданий", "Для вашей специальности пока нет заданий в банке.");
        return;
    }

    containerLayout->addStretch();
    scrollArea->setWidget(container);

    startedAt = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    secondsLeft = 10 * 60; // 10 минут
    timerLabel->setText("Осталось времени: 10:00");
    timer->start(1000);

    DatabaseManager::instance().logAction(m_userLogin, "Начал выполнение экзамена");
    stack->setCurrentIndex(1);
}

void ExamTab::updateTimer() {
    secondsLeft--;
    int mins = secondsLeft / 60;
    int secs = secondsLeft % 60;
    timerLabel->setText(QString("Осталось времени: %1:%2")
                            .arg(mins, 2, 10, QChar('0'))
                            .arg(secs, 2, 10, QChar('0')));

    if (secondsLeft <= 0) {
        timer->stop();
        QMessageBox::information(this, "Время вышло", "Время экзамена истекло. Ваши ответы будут сохранены автоматически.");
        finishExam();
    }
}

void ExamTab::finishExam() {
    timer->stop();

    int testScore = 0;
    bool hasOpenQuestions = false;
    QStringList letters = {"A", "B", "C", "D"};

    // Сначала создаём запись о попытке
    QString finishedAt = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    QSqlQuery qAttempt;
    qAttempt.prepare("INSERT INTO attempts (user_id, specialty_id, started_at, finished_at, test_score, open_score, total_score, status) "
                     "VALUES (:uid, :sid, :start, :end, 0, 0, 0, 'pending_review')");
    qAttempt.bindValue(":uid", m_userId);
    qAttempt.bindValue(":sid", m_specialtyId);
    qAttempt.bindValue(":start", startedAt);
    qAttempt.bindValue(":end", finishedAt);
    qAttempt.exec();

    int attemptId = qAttempt.lastInsertId().toInt();

    // Сохраняем ответы и считаем тестовую часть
    for (const auto& item : currentQuestions) {
        QString ansText;
        int score = 0;

        if (item.type == "test") {
            int checkedId = item.radioGroup ? item.radioGroup->checkedId() : -1;
            if (checkedId >= 0 && checkedId < 4) {
                ansText = letters[checkedId];
                if (ansText == item.correctOpt) {
                    score = item.maxScore;
                    testScore += score;
                }
            }
        } else {
            hasOpenQuestions = true;
            ansText = item.openEdit ? item.openEdit->toPlainText().trimmed() : "";
        }

        QSqlQuery qAns;
        qAns.prepare("INSERT INTO answers (attempt_id, question_id, answer_text, score) "
                     "VALUES (:aid, :qid, :txt, :sc)");
        qAns.bindValue(":aid", attemptId);
        qAns.bindValue(":qid", item.id);
        qAns.bindValue(":txt", ansText);
        qAns.bindValue(":sc", score);
        qAns.exec();
    }

    QString finalStatus = hasOpenQuestions ? "pending_review" : "checked";
    QSqlQuery qUpdate;
    qUpdate.prepare("UPDATE attempts SET test_score = :ts, total_score = :ts, status = :st WHERE id = :id");
    qUpdate.bindValue(":ts", testScore);
    qUpdate.bindValue(":st", finalStatus);
    qUpdate.bindValue(":id", attemptId);
    qUpdate.exec();

    DatabaseManager::instance().logAction(m_userLogin, QString("Завершил экзамен (попытка #%1, тест: %2 б.)").arg(attemptId).arg(testScore));

    QMessageBox::information(this, "Экзамен завершён",
        QString("Ваша работа сохранена!\nБаллы за тестовую часть: %1.\n%2")
            .arg(testScore)
            .arg(hasOpenQuestions ? "Открытые задачи отправлены на проверку экзаменатору." : "Все задания проверены."));

    stack->setCurrentIndex(0);
    emit examFinished();
}

// ==================== ApplicantResultsTab ====================

ApplicantResultsTab::ApplicantResultsTab(int userId, const QString& userLogin, QWidget *parent)
    : QWidget(parent), m_userId(userId), m_userLogin(userLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topLayout = new QHBoxLayout();
    auto *lbl1 = new QLabel("<b>История сдачи экзаменов:</b>", this);
    auto *refreshBtn = new QPushButton("Обновить", this);
    auto *appealBtn = new QPushButton("Подать апелляцию на выбранную попытку", this);

    connect(refreshBtn, &QPushButton::clicked, this, &ApplicantResultsTab::refreshData);
    connect(appealBtn, &QPushButton::clicked, this, &ApplicantResultsTab::submitAppeal);

    topLayout->addWidget(lbl1);
    topLayout->addStretch();
    topLayout->addWidget(refreshBtn);
    topLayout->addWidget(appealBtn);

    attemptsTable = new QTableWidget(this);
    attemptsTable->setColumnCount(6);
    attemptsTable->setHorizontalHeaderLabels({"ID", "Дата завершения", "Тест (баллы)", "Открытые (баллы)", "Итого", "Статус"});
    attemptsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    attemptsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    attemptsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    attemptsTable->setSelectionMode(QAbstractItemView::SingleSelection);

    auto *lbl2 = new QLabel("<b>Мои апелляции:</b>", this);
    appealsTable = new QTableWidget(this);
    appealsTable->setColumnCount(4);
    appealsTable->setHorizontalHeaderLabels({"ID попытки", "Причина", "Статус", "Комментарий экзаменатора"});
    appealsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    appealsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    layout->addLayout(topLayout);
    layout->addWidget(attemptsTable);
    layout->addWidget(lbl2);
    layout->addWidget(appealsTable);

    refreshData();
}

void ApplicantResultsTab::refreshData() {
    attemptsTable->setRowCount(0);
    QSqlQuery q;
    q.prepare("SELECT id, finished_at, test_score, open_score, total_score, status "
              "FROM attempts WHERE user_id = :uid ORDER BY id DESC");
    q.bindValue(":uid", m_userId);
    q.exec();

    while (q.next()) {
        int row = attemptsTable->rowCount();
        attemptsTable->insertRow(row);
        QString statusRu = (q.value(5).toString() == "checked") ? "Проверено" : "На проверке";

        attemptsTable->setItem(row, 0, new QTableWidgetItem(q.value(0).toString()));
        attemptsTable->setItem(row, 1, new QTableWidgetItem(q.value(1).toString()));
        attemptsTable->setItem(row, 2, new QTableWidgetItem(q.value(2).toString()));
        attemptsTable->setItem(row, 3, new QTableWidgetItem(q.value(3).toString()));
        attemptsTable->setItem(row, 4, new QTableWidgetItem(q.value(4).toString()));
        attemptsTable->setItem(row, 5, new QTableWidgetItem(statusRu));
    }

    appealsTable->setRowCount(0);
    QSqlQuery qa;
    qa.prepare("SELECT ap.attempt_id, ap.reason, ap.status, ap.examiner_comment "
               "FROM appeals ap JOIN attempts att ON ap.attempt_id = att.id "
               "WHERE att.user_id = :uid ORDER BY ap.id DESC");
    qa.bindValue(":uid", m_userId);
    qa.exec();

    while (qa.next()) {
        int row = appealsTable->rowCount();
        appealsTable->insertRow(row);
        QString st = (qa.value(2).toString() == "open") ? "На рассмотрении" : "Рассмотрена";

        appealsTable->setItem(row, 0, new QTableWidgetItem(qa.value(0).toString()));
        appealsTable->setItem(row, 1, new QTableWidgetItem(qa.value(1).toString()));
        appealsTable->setItem(row, 2, new QTableWidgetItem(st));
        appealsTable->setItem(row, 3, new QTableWidgetItem(qa.value(3).toString()));
    }
}

void ApplicantResultsTab::submitAppeal() {
    int row = attemptsTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Внимание", "Сначала выберите попытку в таблице выше.");
        return;
    }

    int attemptId = attemptsTable->item(row, 0)->text().toInt();
    bool ok = false;
    QString reason = QInputDialog::getMultiLineText(this, "Подача апелляции",
        QString("Укажите причину апелляции по попытке #%1:").arg(attemptId), "", &ok);

    if (ok && !reason.trimmed().isEmpty()) {
        QSqlQuery q;
        q.prepare("INSERT INTO appeals (attempt_id, reason, status) VALUES (:aid, :r, 'open')");
        q.bindValue(":aid", attemptId);
        q.bindValue(":r", reason.trimmed());
        q.exec();

        DatabaseManager::instance().logAction(m_userLogin, QString("Подал апелляцию по попытке #%1").arg(attemptId));
        QMessageBox::information(this, "Готово", "Апелляция зарегистрирована и отправлена экзаменатору.");
        refreshData();
    }
}