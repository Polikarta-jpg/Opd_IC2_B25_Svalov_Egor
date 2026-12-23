#include "AdminWidgets.h"
#include "DatabaseManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QHeaderView>
#include <QMessageBox>
#include <QDialog>
#include <QLineEdit>
#include <QTextEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFile>
#include <QDateTime>
#include <QSqlQuery>

// ==================== UsersTab ====================

UsersTab::UsersTab(const QString& adminLogin, QWidget *parent)
    : QWidget(parent), m_login(adminLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topBar = new QHBoxLayout();
    auto *lbl = new QLabel("<b>Учётные записи пользователей:</b>", this);
    auto *refreshBtn = new QPushButton("Обновить", this);
    auto *addBtn = new QPushButton("Добавить пользователя", this);
    auto *delBtn = new QPushButton("Удалить выбранного", this);

    connect(refreshBtn, &QPushButton::clicked, this, &UsersTab::refreshUsers);
    connect(addBtn, &QPushButton::clicked, this, &UsersTab::addUser);
    connect(delBtn, &QPushButton::clicked, this, &UsersTab::deleteUser);

    topBar->addWidget(lbl);
    topBar->addStretch();
    topBar->addWidget(refreshBtn);
    topBar->addWidget(addBtn);
    topBar->addWidget(delBtn);

    usersTable = new QTableWidget(this);
    usersTable->setColumnCount(5);
    usersTable->setHorizontalHeaderLabels({"ID", "Логин", "ФИО", "Роль", "Специальность"});
    usersTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    usersTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    usersTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    usersTable->setSelectionMode(QAbstractItemView::SingleSelection);

    layout->addLayout(topBar);
    layout->addWidget(usersTable);

    refreshUsers();
}

void UsersTab::refreshUsers() {
    usersTable->setRowCount(0);
    QSqlQuery q("SELECT u.id, u.login, u.full_name, u.role, COALESCE(s.code || ' ' || s.name, '—') "
                "FROM users u LEFT JOIN specialties s ON u.specialty_id = s.id ORDER BY u.id ASC");

    while (q.next()) {
        int row = usersTable->rowCount();
        usersTable->insertRow(row);
        QString role = q.value(3).toString();
        QString roleRu = (role == "admin") ? "Администратор"
                       : (role == "examiner") ? "Экзаменатор"
                       : "Абитуриент";

        usersTable->setItem(row, 0, new QTableWidgetItem(q.value(0).toString()));
        usersTable->setItem(row, 1, new QTableWidgetItem(q.value(1).toString()));
        usersTable->setItem(row, 2, new QTableWidgetItem(q.value(2).toString()));
        usersTable->setItem(row, 3, new QTableWidgetItem(roleRu));
        usersTable->setItem(row, 4, new QTableWidgetItem(q.value(4).toString()));
    }
}

void UsersTab::addUser() {
    QDialog dlg(this);
    dlg.setWindowTitle("Регистрация пользователя");
    dlg.setMinimumWidth(380);
    auto *form = new QFormLayout(&dlg);

    auto *loginEdit = new QLineEdit(&dlg);
    auto *passEdit = new QLineEdit(&dlg);
    auto *nameEdit = new QLineEdit(&dlg);

    auto *roleBox = new QComboBox(&dlg);
    roleBox->addItem("Абитуриент", "applicant");
    roleBox->addItem("Экзаменатор", "examiner");
    roleBox->addItem("Администратор", "admin");

    auto *specBox = new QComboBox(&dlg);
    QSqlQuery qSpec("SELECT id, code, name FROM specialties");
    while (qSpec.next()) {
        specBox->addItem(qSpec.value(1).toString() + " — " + qSpec.value(2).toString(), qSpec.value(0).toInt());
    }

    connect(roleBox, QOverload<int>::of(&QComboBox::currentIndexChanged), [roleBox, specBox]() {
        specBox->setEnabled(roleBox->currentData().toString() == "applicant");
    });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    form->addRow("Логин:", loginEdit);
    form->addRow("Пароль:", passEdit);
    form->addRow("ФИО:", nameEdit);
    form->addRow("Роль:", roleBox);
    form->addRow("Специальность:", specBox);
    form->addRow(buttons);

    if (dlg.exec() == QDialog::Accepted) {
        QString login = loginEdit->text().trimmed();
        QString pass = passEdit->text();
        QString name = nameEdit->text().trimmed();
        QString role = roleBox->currentData().toString();

        if (login.isEmpty() || pass.isEmpty() || name.isEmpty()) {
            QMessageBox::warning(this, "Ошибка", "Заполните логин, пароль и ФИО.");
            return;
        }

        QSqlQuery q;
        q.prepare("INSERT INTO users (login, password, full_name, role, specialty_id) "
                  "VALUES (:l, :p, :n, :r, :sid)");
        q.bindValue(":l", login);
        q.bindValue(":p", pass);
        q.bindValue(":n", name);
        q.bindValue(":r", role);
        q.bindValue(":sid", role == "applicant" ? specBox->currentData() : QVariant());

        if (!q.exec()) {
            QMessageBox::critical(this, "Ошибка", "Не удалось добавить пользователя (возможно, такой логин уже занят).");
            return;
        }

        DatabaseManager::instance().logAction(m_login, "Добавил пользователя: " + login + " (" + role + ")");
        refreshUsers();
    }
}

void UsersTab::deleteUser() {
    int row = usersTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Внимание", "Выберите пользователя в таблице.");
        return;
    }

    int userId = usersTable->item(row, 0)->text().toInt();
    QString login = usersTable->item(row, 1)->text();

    if (login == m_login) {
        QMessageBox::warning(this, "Ошибка", "Нельзя удалить самого себя.");
        return;
    }

    if (QMessageBox::question(this, "Подтверждение", "Удалить пользователя " + login + "?") == QMessageBox::Yes) {
        QSqlQuery q;
        q.prepare("DELETE FROM users WHERE id = :id");
        q.bindValue(":id", userId);
        q.exec();

        DatabaseManager::instance().logAction(m_login, "Удалил пользователя: " + login);
        refreshUsers();
    }
}

// ==================== QuestionsTab ====================

QuestionsTab::QuestionsTab(const QString& adminLogin, QWidget *parent)
    : QWidget(parent), m_login(adminLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topBar = new QHBoxLayout();
    auto *lbl = new QLabel("<b>Банк тестовых и открытых заданий:</b>", this);
    auto *refreshBtn = new QPushButton("Обновить", this);
    auto *addBtn = new QPushButton("Добавить задание", this);
    auto *delBtn = new QPushButton("Удалить выбранное", this);

    connect(refreshBtn, &QPushButton::clicked, this, &QuestionsTab::refreshQuestions);
    connect(addBtn, &QPushButton::clicked, this, &QuestionsTab::addQuestion);
    connect(delBtn, &QPushButton::clicked, this, &QuestionsTab::deleteQuestion);

    topBar->addWidget(lbl);
    topBar->addStretch();
    topBar->addWidget(refreshBtn);
    topBar->addWidget(addBtn);
    topBar->addWidget(delBtn);

    questionsTable = new QTableWidget(this);
    questionsTable->setColumnCount(6);
    questionsTable->setHorizontalHeaderLabels({"ID", "Специальность", "Тип", "Текст задания", "Верный ответ", "Макс. балл"});
    questionsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    questionsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    questionsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    questionsTable->setSelectionMode(QAbstractItemView::SingleSelection);

    layout->addLayout(topBar);
    layout->addWidget(questionsTable);

    refreshQuestions();
}

void QuestionsTab::refreshQuestions() {
    questionsTable->setRowCount(0);
    QSqlQuery q("SELECT q.id, s.code, q.type, q.text, COALESCE(q.correct_opt, '—'), q.max_score "
                "FROM questions q JOIN specialties s ON q.specialty_id = s.id ORDER BY q.id DESC");

    while (q.next()) {
        int row = questionsTable->rowCount();
        questionsTable->insertRow(row);
        QString typeRu = (q.value(2).toString() == "test") ? "Тест" : "Открытая задача";

        questionsTable->setItem(row, 0, new QTableWidgetItem(q.value(0).toString()));
        questionsTable->setItem(row, 1, new QTableWidgetItem(q.value(1).toString()));
        questionsTable->setItem(row, 2, new QTableWidgetItem(typeRu));
        questionsTable->setItem(row, 3, new QTableWidgetItem(q.value(3).toString()));
        questionsTable->setItem(row, 4, new QTableWidgetItem(q.value(4).toString()));
        questionsTable->setItem(row, 5, new QTableWidgetItem(q.value(5).toString()));
    }
}

void QuestionsTab::addQuestion() {
    QDialog dlg(this);
    dlg.setWindowTitle("Новое задание");
    dlg.setMinimumWidth(450);
    auto *form = new QFormLayout(&dlg);

    auto *specBox = new QComboBox(&dlg);
    QSqlQuery qSpec("SELECT id, code, name FROM specialties");
    while (qSpec.next()) {
        specBox->addItem(qSpec.value(1).toString() + " — " + qSpec.value(2).toString(), qSpec.value(0).toInt());
    }

    auto *typeBox = new QComboBox(&dlg);
    typeBox->addItem("Тестовый вопрос (выбор варианта)", "test");
    typeBox->addItem("Открытая задача (ручная проверка)", "open");

    auto *textEdit = new QTextEdit(&dlg);
    textEdit->setMaximumHeight(80);

    auto *optA = new QLineEdit(&dlg);
    auto *optB = new QLineEdit(&dlg);
    auto *optC = new QLineEdit(&dlg);
    auto *optD = new QLineEdit(&dlg);

    auto *correctBox = new QComboBox(&dlg);
    correctBox->addItems({"A", "B", "C", "D"});

    auto *scoreSpin = new QSpinBox(&dlg);
    scoreSpin->setRange(1, 100);
    scoreSpin->setValue(10);

    connect(typeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), [=]() {
        bool isTest = (typeBox->currentData().toString() == "test");
        optA->setEnabled(isTest);
        optB->setEnabled(isTest);
        optC->setEnabled(isTest);
        optD->setEnabled(isTest);
        correctBox->setEnabled(isTest);
    });

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    form->addRow("Специальность:", specBox);
    form->addRow("Тип задания:", typeBox);
    form->addRow("Текст задания:", textEdit);
    form->addRow("Вариант A:", optA);
    form->addRow("Вариант B:", optB);
    form->addRow("Вариант C:", optC);
    form->addRow("Вариант D:", optD);
    form->addRow("Верный вариант:", correctBox);
    form->addRow("Макс. баллов:", scoreSpin);
    form->addRow(buttons);

    if (dlg.exec() == QDialog::Accepted) {
        QString text = textEdit->toPlainText().trimmed();
        if (text.isEmpty()) {
            QMessageBox::warning(this, "Ошибка", "Введите текст задания.");
            return;
        }

        QString type = typeBox->currentData().toString();
        QSqlQuery q;
        q.prepare("INSERT INTO questions (specialty_id, type, text, opt_a, opt_b, opt_c, opt_d, correct_opt, max_score) "
                  "VALUES (:sid, :t, :txt, :a, :b, :c, :d, :cor, :sc)");
        q.bindValue(":sid", specBox->currentData().toInt());
        q.bindValue(":t", type);
        q.bindValue(":txt", text);
        q.bindValue(":a", type == "test" ? optA->text().trimmed() : QVariant());
        q.bindValue(":b", type == "test" ? optB->text().trimmed() : QVariant());
        q.bindValue(":c", type == "test" ? optC->text().trimmed() : QVariant());
        q.bindValue(":d", type == "test" ? optD->text().trimmed() : QVariant());
        q.bindValue(":cor", type == "test" ? correctBox->currentText() : QVariant());
        q.bindValue(":sc", scoreSpin->value());
        q.exec();

        DatabaseManager::instance().logAction(m_login, "Добавил новое задание (" + type + ")");
        refreshQuestions();
    }
}

void QuestionsTab::deleteQuestion() {
    int row = questionsTable->currentRow();
    if (row < 0) {
        QMessageBox::warning(this, "Внимание", "Выберите задание в таблице.");
        return;
    }

    int qId = questionsTable->item(row, 0)->text().toInt();
    if (QMessageBox::question(this, "Подтверждение", QString("Удалить задание #%1?").arg(qId)) == QMessageBox::Yes) {
        QSqlQuery q;
        q.prepare("DELETE FROM questions WHERE id = :id");
        q.bindValue(":id", qId);
        q.exec();

        DatabaseManager::instance().logAction(m_login, QString("Удалил задание #%1").arg(qId));
        refreshQuestions();
    }
}

// ==================== LogsTab ====================

LogsTab::LogsTab(const QString& adminLogin, QWidget *parent)
    : QWidget(parent), m_login(adminLogin) {

    auto *layout = new QVBoxLayout(this);

    auto *topBar = new QHBoxLayout();
    auto *lbl = new QLabel("<b>Журнал системных событий (логи):</b>", this);
    auto *refreshBtn = new QPushButton("Обновить", this);
    auto *backupBtn = new QPushButton("Создать резервную копию БД", this);

    connect(refreshBtn, &QPushButton::clicked, this, &LogsTab::refreshLogs);
    connect(backupBtn, &QPushButton::clicked, this, &LogsTab::backupDatabase);

    topBar->addWidget(lbl);
    topBar->addStretch();
    topBar->addWidget(refreshBtn);
    topBar->addWidget(backupBtn);

    logsTable = new QTableWidget(this);
    logsTable->setColumnCount(4);
    logsTable->setHorizontalHeaderLabels({"ID", "Дата и время", "Пользователь", "Действие"});
    logsTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    logsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    layout->addLayout(topBar);
    layout->addWidget(logsTable);

    refreshLogs();
}

void LogsTab::refreshLogs() {
    logsTable->setRowCount(0);
    QSqlQuery q("SELECT id, timestamp, user_login, action FROM logs ORDER BY id DESC LIMIT 200");
    while (q.next()) {
        int row = logsTable->rowCount();
        logsTable->insertRow(row);
        logsTable->setItem(row, 0, new QTableWidgetItem(q.value(0).toString()));
        logsTable->setItem(row, 1, new QTableWidgetItem(q.value(1).toString()));
        logsTable->setItem(row, 2, new QTableWidgetItem(q.value(2).toString()));
        logsTable->setItem(row, 3, new QTableWidgetItem(q.value(3).toString()));
    }
}

void LogsTab::backupDatabase() {
    QString defaultName = "exam_system_backup_" + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".db";
    QString destPath = QFileDialog::getSaveFileName(this, "Сохранить резервную копию БД", defaultName, "SQLite DB (*.db)");
    if (destPath.isEmpty()) return;

    if (QFile::exists(destPath)) {
        QFile::remove(destPath);
    }

    if (QFile::copy("exam_system.db", destPath)) {
        DatabaseManager::instance().logAction(m_login, "Создана резервная копия БД: " + destPath);
        QMessageBox::information(this, "Готово", "Резервная копия базы данных успешно сохранена!");
        refreshLogs();
    } else {
        QMessageBox::critical(this, "Ошибка", "Не удалось скопировать файл базы данных.");
    }
}