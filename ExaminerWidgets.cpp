#include "ExaminerWidgets.h"
#include "DatabaseManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QPushButton>
#include <QHeaderView>
#include <QMessageBox>
#include <QDialog>
#include <QTextEdit>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFile>
#include <QTextStream>
#include <QPdfWriter>
#include <QTextDocument>
#include <QPageSize>
#include <QSqlQuery>

// ==================== GradingTab ====================

GradingTab::GradingTab(const QString& examinerLogin, QWidget *parent)
    : QWidget(parent), m_login(examinerLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topBar = new QHBoxLayout();
    auto *lbl = new QLabel("<b>Сданные работы (выберите строку для проверки открытых задач):</b>", this);
    auto *refreshBtn = new QPushButton("Обновить список", this);
    connect(refreshBtn, &QPushButton::clicked, this, &GradingTab::refreshAttempts);

    topBar->addWidget(lbl);
    topBar->addStretch();
    topBar->addWidget(refreshBtn);

    attemptsTable = new QTableWidget(this);
    attemptsTable->setColumnCount(7);
    attemptsTable->setHorizontalHeaderLabels({"ID", "Абитуриент", "Специальность", "Тест", "Открытые", "Итого", "Статус"});
    attemptsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    attemptsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    attemptsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    attemptsTable->setSelectionMode(QAbstractItemView::SingleSelection);
    connect(attemptsTable, &QTableWidget::itemSelectionChanged, this, &GradingTab::onAttemptSelected);

    answersScroll = new QScrollArea(this);
    answersScroll->setWidgetResizable(true);
    answersScroll->setMinimumHeight(200);

    auto *saveBtn = new QPushButton("Сохранить оценки и завершить проверку", this);
    saveBtn->setMinimumHeight(36);
    connect(saveBtn, &QPushButton::clicked, this, &GradingTab::saveGrades);

    layout->addLayout(topBar);
    layout->addWidget(attemptsTable, 1);
    layout->addWidget(new QLabel("<b>Ответы на открытые задачи:</b>", this));
    layout->addWidget(answersScroll, 1);
    layout->addWidget(saveBtn);

    refreshAttempts();
}

void GradingTab::refreshAttempts() {
    attemptsTable->setRowCount(0);
    QSqlQuery q("SELECT a.id, u.full_name, s.code || ' ' || s.name, a.test_score, a.open_score, a.total_score, a.status "
                "FROM attempts a "
                "JOIN users u ON a.user_id = u.id "
                "JOIN specialties s ON a.specialty_id = s.id "
                "ORDER BY a.id DESC");

    while (q.next()) {
        int row = attemptsTable->rowCount();
        attemptsTable->insertRow(row);
        QString st = (q.value(6).toString() == "checked") ? "Проверено" : "На проверке";

        attemptsTable->setItem(row, 0, new QTableWidgetItem(q.value(0).toString()));
        attemptsTable->setItem(row, 1, new QTableWidgetItem(q.value(1).toString()));
        attemptsTable->setItem(row, 2, new QTableWidgetItem(q.value(2).toString()));
        attemptsTable->setItem(row, 3, new QTableWidgetItem(q.value(3).toString()));
        attemptsTable->setItem(row, 4, new QTableWidgetItem(q.value(4).toString()));
        attemptsTable->setItem(row, 5, new QTableWidgetItem(q.value(5).toString()));
        attemptsTable->setItem(row, 6, new QTableWidgetItem(st));
    }
}

void GradingTab::onAttemptSelected() {
    openFields.clear();
    int row = attemptsTable->currentRow();
    if (row < 0) {
        selectedAttemptId = -1;
        answersScroll->setWidget(new QWidget());
        return;
    }

    selectedAttemptId = attemptsTable->item(row, 0)->text().toInt();

    auto *container = new QWidget();
    auto *vbox = new QVBoxLayout(container);

    QSqlQuery q;
    q.prepare("SELECT ans.id, q.text, ans.answer_text, ans.score, q.max_score "
              "FROM answers ans JOIN questions q ON ans.question_id = q.id "
              "WHERE ans.attempt_id = :aid AND q.type = 'open'");
    q.bindValue(":aid", selectedAttemptId);
    q.exec();

    while (q.next()) {
        int ansId = q.value(0).toInt();
        QString qText = q.value(1).toString();
        QString ansText = q.value(2).toString();
        int curScore = q.value(3).toInt();
        int maxScore = q.value(4).toInt();

        auto *box = new QGroupBox(QString("Открытая задача (макс. баллов: %1)").arg(maxScore), container);
        auto *boxLayout = new QVBoxLayout(box);

        auto *qLbl = new QLabel("<b>Вопрос:</b> " + qText, box);
        qLbl->setWordWrap(true);

        auto *aLbl = new QLabel("<b>Ответ абитуриента:</b><br>" + (ansText.isEmpty() ? "<i>(Нет ответа)</i>" : ansText.toHtmlEscaped()), box);
        aLbl->setWordWrap(true);
        aLbl->setStyleSheet("background: #f5f5f5; padding: 6px; border: 1px solid #ddd;");

        auto *scoreRow = new QHBoxLayout();
        scoreRow->addWidget(new QLabel("Выставить балл:", box));
        auto *spin = new QSpinBox(box);
        spin->setRange(0, maxScore);
        spin->setValue(curScore);
        scoreRow->addWidget(spin);
        scoreRow->addStretch();

        boxLayout->addWidget(qLbl);
        boxLayout->addWidget(aLbl);
        boxLayout->addLayout(scoreRow);

        vbox->addWidget(box);
        openFields.append({ansId, spin});
    }

    if (openFields.isEmpty()) {
        vbox->addWidget(new QLabel("В этой работе нет открытых задач.", container));
    }

    vbox->addStretch();
    answersScroll->setWidget(container);
}

void GradingTab::saveGrades() {
    if (selectedAttemptId < 0) {
        QMessageBox::warning(this, "Внимание", "Сначала выберите работу в таблице.");
        return;
    }

    int openSum = 0;
    for (const auto& field : openFields) {
        int sc = field.scoreBox->value();
        openSum += sc;

        QSqlQuery q;
        q.prepare("UPDATE answers SET score = :sc WHERE id = :id");
        q.bindValue(":sc", sc);
        q.bindValue(":id", field.answerId);
        q.exec();
    }

    QSqlQuery qTest;
    qTest.prepare("SELECT test_score FROM attempts WHERE id = :id");
    qTest.bindValue(":id", selectedAttemptId);
    int testScore = (qTest.exec() && qTest.next()) ? qTest.value(0).toInt() : 0;

    int total = testScore + openSum;
    QSqlQuery qUpd;
    qUpd.prepare("UPDATE attempts SET open_score = :os, total_score = :tot, status = 'checked' WHERE id = :id");
    qUpd.bindValue(":os", openSum);
    qUpd.bindValue(":tot", total);
    qUpd.bindValue(":id", selectedAttemptId);
    qUpd.exec();

    DatabaseManager::instance().logAction(m_login, QString("Проверил попытку #%1 (открытые: %2, итого: %3)").arg(selectedAttemptId).arg(openSum).arg(total));
    QMessageBox::information(this, "Сохранено", QString("Оценки сохранены! Итоговый балл: %1").arg(total));
    refreshAttempts();
}

// ==================== AppealsTab ====================

AppealsTab::AppealsTab(const QString& examinerLogin, QWidget *parent)
    : QWidget(parent), m_login(examinerLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topBar = new QHBoxLayout();
    auto *lbl = new QLabel("<b>Заявки на апелляцию:</b>", this);
    auto *refreshBtn = new QPushButton("Обновить", this);
    auto *processBtn = new QPushButton("Рассмотреть выбранную апелляцию", this);

    connect(refreshBtn, &QPushButton::clicked, this, &AppealsTab::refreshAppeals);
    connect(processBtn, &QPushButton::clicked, this, &AppealsTab::processAppeal);

    topBar->addWidget(lbl);
    topBar->addStretch();
    topBar->addWidget(refreshBtn);
    topBar->addWidget(processBtn);

    appealsTable = new QTableWidget(this);
    appealsTable->setColumnCount(7);
    appealsTable->setHorizontalHeaderLabels({"ID", "Попытка", "Абитуриент", "Итоговый балл", "Причина", "Статус", "Комментарий"});
    appealsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    appealsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    appealsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    appealsTable->setSelectionMode(QAbstractItemView::SingleSelection);

    layout->addLayout(topBar);
    layout->addWidget(appealsTable);

    refreshAppeals();
}

void AppealsTab::refreshAppeals() {
    appealsTable->setRowCount(0);
    QSqlQuery q("SELECT ap.id, ap.attempt_id, u.full_name, att.total_score, ap.reason, ap.status, ap.examiner_comment "
                "FROM appeals ap "
                "JOIN attempts att ON ap.attempt_id = att.id "
                "JOIN users u ON att.user_id = u.id "
                "ORDER BY ap.id DESC");

    while (q.next()) {
        int row = appealsTable->rowCount();
        appealsTable->insertRow(row);
        QString st = (q.value(5).toString() == "open") ? "На рассмотрении" : "Рассмотрена";

        appealsTable->setItem(row, 0, new QTableWidgetItem(q.value(0).toString()));
        appealsTable->setItem(row, 1, new QTableWidgetItem(q.value(1).toString()));
        appealsTable->setItem(row, 2, new QTableWidgetItem(q.value(2).toString()));
        appealsTable->setItem(row, 3, new QTableWidgetItem(q.value(3).toString()));
        appealsTable->setItem(row, 4, new QTableWidgetItem(q.value(4).toString()));
        appealsTable->setItem(row, 5, new QTableWidgetItem(st));
        appealsTable->setItem(row, 6, new QTableWidgetItem(q.value(6).toString()));
    }
}

void AppealsTab::processAppeal() {
    int row = appealsTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Внимание", "Выберите апелляцию в таблице.");
        return;
    }

    int appealId = appealsTable->item(row, 0)->text().toInt();
    int attemptId = appealsTable->item(row, 1)->text().toInt();
    int currentTotal = appealsTable->item(row, 3)->text().toInt();

    QDialog dlg(this);
    dlg.setWindowTitle(QString("Рассмотрение апелляции #%1").arg(appealId));
    auto *form = new QFormLayout(&dlg);

    auto *newScoreSpin = new QSpinBox(&dlg);
    newScoreSpin->setRange(0, 100);
    newScoreSpin->setValue(currentTotal);

    auto *commentEdit = new QTextEdit(&dlg);
    commentEdit->setPlaceholderText("Введите решение и комментарий экзаменатора...");
    commentEdit->setMaximumHeight(100);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    form->addRow("Новый итоговый балл:", newScoreSpin);
    form->addRow("Комментарий:", commentEdit);
    form->addRow(buttons);

    if (dlg.exec() == QDialog::Accepted) {
        QSqlQuery qAp;
        qAp.prepare("UPDATE appeals SET status = 'resolved', examiner_comment = :c WHERE id = :id");
        qAp.bindValue(":c", commentEdit->toPlainText().trimmed());
        qAp.bindValue(":id", appealId);
        qAp.exec();

        QSqlQuery qAtt;
        qAtt.prepare("UPDATE attempts SET total_score = :tot, status = 'checked' WHERE id = :aid");
        qAtt.bindValue(":tot", newScoreSpin->value());
        qAtt.bindValue(":aid", attemptId);
        qAtt.exec();

        DatabaseManager::instance().logAction(m_login, QString("Рассмотрел апелляцию #%1 (новый итог: %2)").arg(appealId).arg(newScoreSpin->value()));
        refreshAppeals();
    }
}

// ==================== RatingsTab ====================

RatingsTab::RatingsTab(const QString& examinerLogin, QWidget *parent)
    : QWidget(parent), m_login(examinerLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topBar = new QHBoxLayout();
    topBar->addWidget(new QLabel("Специальность:", this));

    specialtyFilter = new QComboBox(this);
    specialtyFilter->addItem("Все специальности", -1);
    QSqlQuery qSpec("SELECT id, code, name FROM specialties");
    while (qSpec.next()) {
        specialtyFilter->addItem(qSpec.value(1).toString() + " — " + qSpec.value(2).toString(), qSpec.value(0).toInt());
    }
    connect(specialtyFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &RatingsTab::refreshRatings);

    auto *refreshBtn = new QPushButton("Обновить", this);
    auto *csvBtn = new QPushButton("Экспорт в CSV (Excel)", this);
    auto *pdfBtn = new QPushButton("Экспорт в PDF", this);

    connect(refreshBtn, &QPushButton::clicked, this, &RatingsTab::refreshRatings);
    connect(csvBtn, &QPushButton::clicked, this, &RatingsTab::exportToCsv);
    connect(pdfBtn, &QPushButton::clicked, this, &RatingsTab::exportToPdf);

    topBar->addWidget(specialtyFilter);
    topBar->addStretch();
    topBar->addWidget(refreshBtn);
    topBar->addWidget(csvBtn);
    topBar->addWidget(pdfBtn);

    ratingsTable = new QTableWidget(this);
    ratingsTable->setColumnCount(7);
    ratingsTable->setHorizontalHeaderLabels({"Место", "ФИО абитуриента", "Специальность", "Тест", "Открытые", "Итого", "Статус"});
    ratingsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ratingsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    layout->addLayout(topBar);
    layout->addWidget(ratingsTable);

    refreshRatings();
}

void RatingsTab::refreshRatings() {
    ratingsTable->setRowCount(0);
    int specId = specialtyFilter->currentData().toInt();

    QString sql = "SELECT u.full_name, s.code || ' ' || s.name, a.test_score, a.open_score, a.total_score, a.status "
                  "FROM attempts a "
                  "JOIN users u ON a.user_id = u.id "
                  "JOIN specialties s ON a.specialty_id = s.id ";
    if (specId != -1) {
        sql += "WHERE a.specialty_id = :sid ";
    }
    sql += "ORDER BY a.total_score DESC, a.id ASC";

    QSqlQuery q;
    q.prepare(sql);
    if (specId != -1) q.bindValue(":sid", specId);
    q.exec();

    int place = 1;
    while (q.next()) {
        int row = ratingsTable->rowCount();
        ratingsTable->insertRow(row);
        QString st = (q.value(5).toString() == "checked") ? "Проверено" : "На проверке";

        ratingsTable->setItem(row, 0, new QTableWidgetItem(QString::number(place++)));
        ratingsTable->setItem(row, 1, new QTableWidgetItem(q.value(0).toString()));
        ratingsTable->setItem(row, 2, new QTableWidgetItem(q.value(1).toString()));
        ratingsTable->setItem(row, 3, new QTableWidgetItem(q.value(2).toString()));
        ratingsTable->setItem(row, 4, new QTableWidgetItem(q.value(3).toString()));
        ratingsTable->setItem(row, 5, new QTableWidgetItem(q.value(4).toString()));
        ratingsTable->setItem(row, 6, new QTableWidgetItem(st));
    }
}

void RatingsTab::exportToCsv() {
    QString path = QFileDialog::getSaveFileName(this, "Сохранить рейтинг в CSV", "ratings.csv", "CSV Files (*.csv)");
    if (path.isEmpty()) return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::critical(this, "Ошибка", "Не удалось открыть файл для записи.");
        return;
    }

    // UTF-8 BOM, чтобы Excel корректно открывал кириллицу
    file.write("\xEF\xBB\xBF");
    QTextStream out(&file);

    out << "Место;ФИО абитуриента;Специальность;Тест;Открытые;Итого;Статус\n";
    for (int r = 0; r < ratingsTable->rowCount(); ++r) {
        QStringList cols;
        for (int c = 0; c < ratingsTable->columnCount(); ++c) {
            cols << ratingsTable->item(r, c)->text();
        }
        out << cols.join(";") << "\n";
    }
    file.close();

    DatabaseManager::instance().logAction(m_login, "Экспорт рейтингов в CSV: " + path);
    QMessageBox::information(this, "Готово", "Рейтинговый список успешно сохранён в CSV (открывается в Excel).");
}

void RatingsTab::exportToPdf() {
    QString path = QFileDialog::getSaveFileName(this, "Сохранить рейтинг в PDF", "ratings.pdf", "PDF Files (*.pdf)");
    if (path.isEmpty()) return;

    QString html = "<h2>Рейтинговый список абитуриентов</h2>"
                   "<p>Фильтр: " + specialtyFilter->currentText() + "</p>"
                   "<table border='1' cellspacing='0' cellpadding='5' width='100%'>"
                   "<tr style='background-color:#e0e0e0;'>"
                   "<th>Место</th><th>ФИО</th><th>Специальность</th><th>Тест</th><th>Открытые</th><th>Итого</th><th>Статус</th></tr>";

    for (int r = 0; r < ratingsTable->rowCount(); ++r) {
        html += "<tr>";
        for (int c = 0; c < ratingsTable->columnCount(); ++c) {
            html += "<td>" + ratingsTable->item(r, c)->text().toHtmlEscaped() + "</td>";
        }
        html += "</tr>";
    }
    html += "</table>";

    QPdfWriter writer(path);
    writer.setPageSize(QPageSize(QPageSize::A4));
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&writer);

    DatabaseManager::instance().logAction(m_login, "Экспорт рейтингов в PDF: " + path);
    QMessageBox::information(this, "Готово", "Рейтинговый список успешно сохранён в PDF.");
}