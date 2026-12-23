#include "MainWindow.h"
#include "DatabaseManager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QPushButton>
#include <QMessageBox>
#include <QSqlQuery>
#include "ApplicantWidgets.h"
#include "ExaminerWidgets.h"
#include "AdminWidgets.h"

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("АС «Вступительные экзамены»");
    resize(900, 600);

    stackedWidget = new QStackedWidget(this);
    stackedWidget->addWidget(createLoginPage());     // индекс 0
    stackedWidget->addWidget(createWorkspacePage()); // индекс 1

    setCentralWidget(stackedWidget);
    stackedWidget->setCurrentIndex(0);
}

QWidget* MainWindow::createLoginPage() {
    auto *page = new QWidget(this);
    auto *outerLayout = new QVBoxLayout(page);

    auto *title = new QLabel("<h2>Автоматизированная система<br>«Вступительные экзамены»</h2>", page);
    title->setAlignment(Qt::AlignCenter);

    auto *formWidget = new QWidget(page);
    formWidget->setMaximumWidth(350);
    auto *formLayout = new QFormLayout(formWidget);

    loginInput = new QLineEdit(formWidget);
    loginInput->setPlaceholderText("Введите логин");

    passwordInput = new QLineEdit(formWidget);
    passwordInput->setPlaceholderText("Введите пароль");
    passwordInput->setEchoMode(QLineEdit::Password);

    auto *loginBtn = new QPushButton("Войти", formWidget);
    loginBtn->setMinimumHeight(35);

    auto *hintLabel = new QLabel(
        "<small>Тестовые аккаунты:<br>"
        "Админ: <b>admin / admin</b><br>"
        "Экзаменатор: <b>examiner / 1234</b><br>"
        "Абитуриент: <b>student / 1234</b></small>", formWidget);
    hintLabel->setAlignment(Qt::AlignCenter);
    hintLabel->setStyleSheet("color: gray; margin-top: 10px;");

    formLayout->addRow("Логин:", loginInput);
    formLayout->addRow("Пароль:", passwordInput);
    formLayout->addRow(loginBtn);
    formLayout->addRow(hintLabel);

    outerLayout->addStretch();
    outerLayout->addWidget(title);
    outerLayout->addSpacing(20);
    outerLayout->addWidget(formWidget, 0, Qt::AlignCenter);
    outerLayout->addStretch();

    connect(loginBtn, &QPushButton::clicked, this, &MainWindow::handleLogin);
    connect(passwordInput, &QLineEdit::returnPressed, this, &MainWindow::handleLogin);

    return page;
}

QWidget* MainWindow::createWorkspacePage() {
    auto *page = new QWidget(this);
    auto *layout = new QVBoxLayout(page);

    auto *topBar = new QHBoxLayout();
    userInfoLabel = new QLabel(page);
    userInfoLabel->setStyleSheet("font-weight: bold; font-size: 14px;");

    auto *logoutBtn = new QPushButton("Выйти из аккаунта", page);
    connect(logoutBtn, &QPushButton::clicked, this, &MainWindow::handleLogout);

    topBar->addWidget(userInfoLabel);
    topBar->addStretch();
    topBar->addWidget(logoutBtn);

    workspaceTabs = new QTabWidget(page);

    layout->addLayout(topBar);
    layout->addWidget(workspaceTabs);

    return page;
}

void MainWindow::handleLogin() {
    QString login = loginInput->text().trimmed();
    QString password = passwordInput->text();

    if (login.isEmpty() || password.isEmpty()) {
        QMessageBox::warning(this, "Ошибка", "Введите логин и пароль.");
        return;
    }

    QSqlQuery query;
    query.prepare("SELECT id, login, full_name, role, specialty_id FROM users WHERE login = :login AND password = :pass");
    query.bindValue(":login", login);
    query.bindValue(":pass", password);

    if (query.exec() && query.next()) {
        currentUser.id = query.value(0).toInt();
        currentUser.login = query.value(1).toString();
        currentUser.fullName = query.value(2).toString();
        currentUser.role = query.value(3).toString();
        currentUser.specialtyId = query.value(4).isNull() ? -1 : query.value(4).toInt();

        DatabaseManager::instance().logAction(currentUser.login, "Вход в систему");

        QString roleRu = (currentUser.role == "admin") ? "Администратор"
                       : (currentUser.role == "examiner") ? "Экзаменатор"
                       : "Абитуриент";
        userInfoLabel->setText(QString("%1  |  Роль: %2").arg(currentUser.fullName, roleRu));

        buildTabsForRole();
        stackedWidget->setCurrentIndex(1);
    } else {
        QMessageBox::critical(this, "Ошибка входа", "Неверный логин или пароль.");
    }
}

void MainWindow::handleLogout() {
    DatabaseManager::instance().logAction(currentUser.login, "Выход из системы");
    currentUser = UserInfo{};
    loginInput->clear();
    passwordInput->clear();
    workspaceTabs->clear();
    stackedWidget->setCurrentIndex(0);
}

void MainWindow::buildTabsForRole() {
    workspaceTabs->clear();

    auto addPlaceholder = [this](const QString& tabTitle, const QString& text) {
        auto *lbl = new QLabel(text);
        lbl->setAlignment(Qt::AlignCenter);
        workspaceTabs->addTab(lbl, tabTitle);
    };

    if (currentUser.role == "applicant") {
        auto *examTab = new ExamTab(currentUser.id, currentUser.login, currentUser.specialtyId, this);
        auto *resultsTab = new ApplicantResultsTab(currentUser.id, currentUser.login, this);
        connect(examTab, &ExamTab::examFinished, resultsTab, &ApplicantResultsTab::refreshData);

        workspaceTabs->addTab(examTab, "Сдача экзамена");
        workspaceTabs->addTab(resultsTab, "Мои результаты и апелляции");
    } else if (currentUser.role == "examiner") {
        workspaceTabs->addTab(new GradingTab(currentUser.login, this), "Проверка работ");
        workspaceTabs->addTab(new AppealsTab(currentUser.login, this), "Апелляции");
        workspaceTabs->addTab(new RatingsTab(currentUser.login, this), "Рейтинги и экспорт");
    } else if (currentUser.role == "admin") {
        workspaceTabs->addTab(new UsersTab(currentUser.login, this), "Пользователи");
        workspaceTabs->addTab(new QuestionsTab(currentUser.login, this), "Банк заданий");
        workspaceTabs->addTab(new LogsTab(currentUser.login, this), "Журнал событий (Логи)");
    }
}