#include <QApplication>
#include <QMessageBox>
#include "DatabaseManager.h"
#include "MainWindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    if (!DatabaseManager::instance().init()) {
        QMessageBox::critical(nullptr, "Ошибка", "Не удалось инициализировать базу данных SQLite!");
        return -1;
    }

    MainWindow window;
    window.show();
    return app.exec();
}