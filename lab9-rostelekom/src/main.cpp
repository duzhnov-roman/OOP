#include "Database.h"
#include "MainWindow.h"
#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <exception>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    try
    {
        const QString databasePath =
            QDir(QCoreApplication::applicationDirPath()).filePath("../graphlab.sqlite");

        Database database(databasePath);
        MainWindow window(database);
        window.show();

        return app.exec();
    }
    catch (const std::exception& e)
    {
        QMessageBox::critical(nullptr, "Ошибка", QString::fromUtf8(e.what()));
        return 1;
    }
}
