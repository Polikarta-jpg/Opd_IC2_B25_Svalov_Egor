#ifndef DATABASEMANAGER_H
#define DATABASEMANAGER_H

#include <QSqlDatabase>
#include <QString>

class DatabaseManager {
public:
    static DatabaseManager& instance();

    bool init(const QString& dbPath = "exam_system.db");
    void logAction(const QString& userLogin, const QString& action);

private:
    DatabaseManager() = default;
    bool createTables();
    void seedInitialData();

    QSqlDatabase db;
};

#endif // DATABASEMANAGER_H