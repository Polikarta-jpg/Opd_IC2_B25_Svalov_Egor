#include "DatabaseManager.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QDebug>

DatabaseManager& DatabaseManager::instance() {
    static DatabaseManager inst;
    return inst;
}

bool DatabaseManager::init(const QString& dbPath) {
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName(dbPath);

    if (!db.open()) {
        qDebug() << "Ошибка открытия БД:" << db.lastError().text();
        return false;
    }

    if (!createTables()) {
        return false;
    }

    seedInitialData();
    return true;
}

bool DatabaseManager::createTables() {
    QSqlQuery query;

    // 1. Специальности
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS specialties ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "code TEXT NOT NULL,"
        "name TEXT NOT NULL)")) return false;

    // 2. Пользователи (роли: admin, examiner, applicant)
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS users ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "login TEXT UNIQUE NOT NULL,"
        "password TEXT NOT NULL,"
        "full_name TEXT NOT NULL,"
        "role TEXT NOT NULL,"
        "specialty_id INTEGER,"
        "FOREIGN KEY(specialty_id) REFERENCES specialties(id))")) return false;

    // 3. Банк заданий (type: 'test' или 'open')
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS questions ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "specialty_id INTEGER NOT NULL,"
        "type TEXT NOT NULL,"
        "text TEXT NOT NULL,"
        "opt_a TEXT,"
        "opt_b TEXT,"
        "opt_c TEXT,"
        "opt_d TEXT,"
        "correct_opt TEXT,"
        "max_score INTEGER NOT NULL DEFAULT 1,"
        "FOREIGN KEY(specialty_id) REFERENCES specialties(id))")) return false;

    // 4. Попытки сдачи экзамена
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS attempts ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "user_id INTEGER NOT NULL,"
        "specialty_id INTEGER NOT NULL,"
        "started_at TEXT,"
        "finished_at TEXT,"
        "test_score INTEGER DEFAULT 0,"
        "open_score INTEGER DEFAULT 0,"
        "total_score INTEGER DEFAULT 0,"
        "status TEXT DEFAULT 'pending_review',"
        "FOREIGN KEY(user_id) REFERENCES users(id))")) return false;

    // 5. Ответы абитуриента
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS answers ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "attempt_id INTEGER NOT NULL,"
        "question_id INTEGER NOT NULL,"
        "answer_text TEXT,"
        "score INTEGER DEFAULT 0,"
        "FOREIGN KEY(attempt_id) REFERENCES attempts(id),"
        "FOREIGN KEY(question_id) REFERENCES questions(id))")) return false;

    // 6. Апелляции
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS appeals ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "attempt_id INTEGER NOT NULL,"
        "reason TEXT NOT NULL,"
        "status TEXT DEFAULT 'open',"
        "examiner_comment TEXT,"
        "FOREIGN KEY(attempt_id) REFERENCES attempts(id))")) return false;

    // 7. Журнал событий (логи)
    if (!query.exec(
        "CREATE TABLE IF NOT EXISTS logs ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "timestamp TEXT NOT NULL,"
        "user_login TEXT NOT NULL,"
        "action TEXT NOT NULL)")) return false;

    return true;
}

void DatabaseManager::seedInitialData() {
    QSqlQuery query("SELECT COUNT(*) FROM users");
    if (query.next() && query.value(0).toInt() > 0) {
        return; // Данные уже есть
    }

    // Добавляем специальности
    query.exec("INSERT INTO specialties (code, name) VALUES ('09.03.02', 'Информационные системы и технологии')");
    query.exec("INSERT INTO specialties (code, name) VALUES ('09.03.01', 'Информатика и вычислительная техника')");

    // Добавляем тестовых пользователей (логин / пароль)
    query.exec("INSERT INTO users (login, password, full_name, role) VALUES ('admin', 'admin', 'Администратор Системы', 'admin')");
    query.exec("INSERT INTO users (login, password, full_name, role) VALUES ('examiner', '1234', 'Петров П.П. (Экзаменатор)', 'examiner')");
    query.exec("INSERT INTO users (login, password, full_name, role, specialty_id) VALUES ('student', '1234', 'Иванов Иван Иванович', 'applicant', 1)");

    // Добавляем тестовые вопросы (закрытые + открытая задача)
    query.exec("INSERT INTO questions (specialty_id, type, text, opt_a, opt_b, opt_c, opt_d, correct_opt, max_score) "
               "VALUES (1, 'test', 'Какая структура данных работает по принципу LIFO?', 'Очередь', 'Стек', 'Список', 'Дерево', 'B', 10)");
    query.exec("INSERT INTO questions (specialty_id, type, text, opt_a, opt_b, opt_c, opt_d, correct_opt, max_score) "
               "VALUES (1, 'test', 'Какой оператор в SQL используется для выборки данных?', 'INSERT', 'UPDATE', 'SELECT', 'DELETE', 'C', 10)");
    query.exec("INSERT INTO questions (specialty_id, type, text, max_score) "
               "VALUES (1, 'open', 'Напишите алгоритм проверки числа на простоту (на C++ или псевдокоде).', 30)");

    logAction("system", "Инициализация базы данных и загрузка тестовых данных");
}

void DatabaseManager::logAction(const QString& userLogin, const QString& action) {
    QSqlQuery query;
    query.prepare("INSERT INTO logs (timestamp, user_login, action) VALUES (:ts, :login, :act)");
    query.bindValue(":ts", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss"));
    query.bindValue(":login", userLogin);
    query.bindValue(":act", action);
    query.exec();
}