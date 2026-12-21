#include "mainWidget.h"
#include "clickSoundFilter.h"
#include <QApplication>
#include <QFontDatabase>
#include <QIcon>
#include <QDebug>

void loadFont()
{
    int fontID = QFontDatabase::addApplicationFont(":/folder/res/font/unifont-16.0.04.ttf");
    if (fontID == -1)
    {
        qWarning() << "字体加载失败，继续以默认字体运行";
        return;
    }
    QStringList families = QFontDatabase::applicationFontFamilies(fontID);
    if (families.isEmpty())
    {
        qWarning() << "未能获取字体族名，继续以默认字体运行";
        return;
    }
    QString family = families.first();
    qInfo() << "已加载字体族: " << family;
    QApplication::setFont(QFont(family, 12));
}

int main(int argc, char *argv[])
{
    qSetMessagePattern("[%{time yyyy-MM-dd HH:mm:ss.zzz}] [%{type}] [%{category}] %{message}");
    QApplication a(argc, argv);
    a.setWindowIcon(QIcon(":/folder/res/background/robot_icon.png"));

    loadFont();

    clickSoundFilter *filter = new clickSoundFilter(&a);
    a.installEventFilter(filter);

    mainWidget w;
    w.show();
    return QApplication::exec();
}
