#ifndef APPLICANTWIDGETS_H
#define APPLICANTWIDGETS_H

#include <QWidget>
#include <QTimer>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTableWidget>
#include <QButtonGroup>
#include <QTextEdit>
#include <QVector>

struct QuestionItem {
    int id;
    QString type; // "test" или "open"
    QString text;
    QString correctOpt;
    int maxScore;
    QButtonGroup *radioGroup = nullptr;
    QTextEdit *openEdit = nullptr;
};

class ExamTab : public QWidget {
    Q_OBJECT
public:
    ExamTab(int userId, const QString& userLogin, int specialtyId, QWidget *parent = nullptr);

    signals:
        void examFinished();

private slots:
    void startExam();
    void updateTimer();
    void finishExam();

private:
    int m_userId;
    QString m_userLogin;
    int m_specialtyId;

    QStackedWidget *stack;
    QLabel *timerLabel;
    QScrollArea *scrollArea;
    QTimer *timer;
    int secondsLeft = 0;
    QString startedAt;

    QVector<QuestionItem> currentQuestions;
};

class ApplicantResultsTab : public QWidget {
    Q_OBJECT
public:
    ApplicantResultsTab(int userId, const QString& userLogin, QWidget *parent = nullptr);

public slots:
    void refreshData();

private slots:
    void submitAppeal();

private:
    int m_userId;
    QString m_userLogin;

    QTableWidget *attemptsTable;
    QTableWidget *appealsTable;
};

#endif // APPLICANTWIDGETS_H