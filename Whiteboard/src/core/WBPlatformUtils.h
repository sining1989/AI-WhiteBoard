#ifndef SOPLATFORMUTILS_H_
#define SOPLATFORMUTILS_H_

#include <QtCore>
#include <QIcon>
#include <QProcess>

class SOPlatformUtils
{
    Q_DECLARE_TR_FUNCTIONS(SOPlatformUtils)

    private:
        SOPlatformUtils();
		
	public:
        static void init();

        static QString applicationResourcesDirectory();

        static QString translationPath(QString pFilePrefix, QString pLanguage);
        static QString systemLanguage();

        static QStringList availableTranslations();
		static void showFullScreen(QWidget * pWidget);
        static void showOSK(bool show);

		static QStringList allFiles(const QString& pDirPath, const bool isRecurive = true);
		static QString normalizeFilePath(const QString& pFilePath);
		static QString readTextFile(QString path);

};

#endif /* SOPLATFORMUTILS_H_ */
