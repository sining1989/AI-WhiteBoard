#include "SOPlatformUtils.h"

#include <QtWidgets>
#include <QProcess>
#include <qt_windows.h>
#include <shellapi.h>

#include "memcheck.h"

void SOPlatformUtils::init()
{

}

QString SOPlatformUtils::applicationResourcesDirectory()
{
    return QApplication::applicationDirPath();
}

QStringList SOPlatformUtils::availableTranslations()
{
    QString translationsPath = applicationResourcesDirectory() + "/" + "Language" + "/";
    QStringList translationsList = allFiles(translationsPath);
    QRegExp sankoreTranslationFiles(".*SafetyOperation_.*.qm");
    translationsList=translationsList.filter(sankoreTranslationFiles);
    return translationsList.replaceInStrings(QRegExp("(.*)SafetyOperation_(.*).qm"),"\\2");
}

QString SOPlatformUtils::translationPath(QString pFilePrefix,QString pLanguage)
{
    QString qmPath = applicationResourcesDirectory() + "/" + "Language" + "/" + pFilePrefix + pLanguage + ".qm";
    return qmPath;
}

QString SOPlatformUtils::systemLanguage()
{
    return QLocale::system().name();
}

void SOPlatformUtils::showFullScreen(QWidget *pWidget)
{
    pWidget->showFullScreen();
}

void SOPlatformUtils::showOSK(bool show)
{
    if (show) {
        // 优先使用运行目录下的虚拟键盘
        QString appDir = QApplication::applicationDirPath();
        QStringList keyboardNames = {"osk.exe", "VirtualKeyboard.exe", "TouchKeyboard.exe", "键盘.exe"};
        
        QString customKeyboard;
        for (const QString& name : keyboardNames) {
            QString path = appDir + "/" + name;
            if (QFile::exists(path)) {
                customKeyboard = path;
                break;
            }
        }
        
        if (!customKeyboard.isEmpty()) {
            // 使用运行目录下的虚拟键盘
            QProcess oskProcess;
            oskProcess.startDetached(customKeyboard, QStringList());
        } else {
            // 回退到系统键盘
            QString windir = qgetenv("WINDIR");
            QString osk_path = windir + "\\System32\\osk.exe";
            if (QFile::exists(osk_path)) {
                QProcess oskProcess;
                oskProcess.startDetached("explorer.exe", QStringList() << osk_path);
            }
        }
    }

    else {
        HWND oskWindow = ::FindWindow(TEXT("OSKMainClass"), NULL);
        if (oskWindow)
            PostMessage(oskWindow, WM_SYSCOMMAND, SC_CLOSE, 0);
    }
}


QStringList SOPlatformUtils::allFiles(const QString& pDirPath, bool isRecursive)
{
	QStringList result;
	if (pDirPath == "" || pDirPath == "." || pDirPath == "..")
		return result;

	QDir dir(pDirPath);

	foreach(QFileInfo dirContent, dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name))
	{
		if (isRecursive && dirContent.isDir())
		{
			result << allFiles(dirContent.absoluteFilePath());
		}
		else
		{
			result << dirContent.absoluteFilePath();
		}
	}
	return result;
}


QString SOPlatformUtils::normalizeFilePath(const QString& pFilePath)
{
	QString result = pFilePath;
	return result.replace("\\", "/");
}

QString SOPlatformUtils::readTextFile(QString path)
{
 	QFile file(path);

	if (file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		QTextStream in(&file);
		return in.readAll();
	}

	return "";
}