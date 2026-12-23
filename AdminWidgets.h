#ifndef ADMINWIDGETS_H
#define ADMINWIDGETS_H

#include <QWidget>
#include <QTableWidget>

class UsersTab : public QWidget {
    Q_OBJECT
public:
    explicit UsersTab(const QString& adminLogin, QWidget *parent = nullptr);

public slots:
    void refreshUsers();

private slots:
    void addUser();
    void deleteUser();

private:
    QString m_login;
    QTableWidget *usersTable;
};

class QuestionsTab : public QWidget {
    Q_OBJECT
public:
    explicit QuestionsTab(const QString& adminLogin, QWidget *parent = nullptr);

public slots:
    void refreshQuestions();

private slots:
    void addQuestion();
    void deleteQuestion();

private:
    QString m_login;
    QTableWidget *questionsTable;
};

class LogsTab : public QWidget {
    Q_OBJECT
public:
    explicit LogsTab(const QString& adminLogin, QWidget *parent = nullptr);

public slots:
    void refreshLogs();

private slots:
    void backupDatabase();

private:
    QString m_login;
    QTableWidget *logsTable;
};

#endif // ADMINWIDGETS_H