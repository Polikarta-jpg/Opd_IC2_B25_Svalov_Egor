#ifndef EXAMINERWIDGETS_H
#define EXAMINERWIDGETS_H

#include <QWidget>
#include <QTableWidget>
#include <QScrollArea>
#include <QSpinBox>
#include <QComboBox>
#include <QVector>

struct OpenAnswerField {
    int answerId;
    QSpinBox *scoreBox;
};

class GradingTab : public QWidget {
    Q_OBJECT
public:
    explicit GradingTab(const QString& examinerLogin, QWidget *parent = nullptr);

public slots:
    void refreshAttempts();

private slots:
    void onAttemptSelected();
    void saveGrades();

private:
    QString m_login;
    int selectedAttemptId = -1;

    QTableWidget *attemptsTable;
    QScrollArea *answersScroll;
    QVector<OpenAnswerField> openFields;
};

class AppealsTab : public QWidget {
    Q_OBJECT
public:
    explicit AppealsTab(const QString& examinerLogin, QWidget *parent = nullptr);

public slots:
    void refreshAppeals();

private slots:
    void processAppeal();

private:
    QString m_login;
    QTableWidget *appealsTable;
};

class RatingsTab : public QWidget {
    Q_OBJECT
public:
    explicit RatingsTab(const QString& examinerLogin, QWidget *parent = nullptr);

public slots:
    void refreshRatings();

private slots:
    void exportToCsv();
    void exportToPdf();

private:
    QString m_login;
    QComboBox *specialtyFilter;
    QTableWidget *ratingsTable;
};

#endif // EXAMINERWIDGETS_H