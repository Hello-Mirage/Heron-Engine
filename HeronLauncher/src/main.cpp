#include <QApplication>
#include "EditorStyle.h"
#include "LauncherWindow.h"

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setOrganizationName("HeronEngine");
    app.setApplicationName("HeronProjectHub");

    EditorStyle::ApplyTheme(app);

    LauncherWindow w;
    w.show();
    return app.exec();
}
