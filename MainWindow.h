#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QLineEdit>
#include <QLabel>
#include <QTabWidget>

struct UserInfo {
    int id = -1;
    QString login;
    QString fullName;
    QString role; // "admin", "examiner", "applicant"
    int specialtyId = -1;
};

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void handleLogin();
    void handleLogout();

private:
    QWidget* createLoginPage();
    QWidget* createWorkspacePage();
    void buildTabsForRole();

    QStackedWidget *stackedWidget;
    QLineEdit *loginInput;
    QLineEdit *passwordInput;
    QLabel *userInfoLabel;
    QTabWidget *workspaceTabs;

    UserInfo currentUser;
};

#endif // MAINWINDOW_H