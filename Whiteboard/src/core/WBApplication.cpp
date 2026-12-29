#include "SOApplication.h"

#include <QtWidgets>
#include <QFontDatabase>
#include <QStyleFactory>

#include "SOSettings.h"
#include "SOSetting.h"

#include "SOPlatformUtils.h"

#include "SOApplicationController.h"
#include "SOResources.h"
#include "memcheck.h"
#include "common.h"


QObject* SOApplication::staticMemoryCleaner = 0;


SOApplication::SOApplication(const QString &id, int &argc, char **argv) : QtSingleApplication(id, argc, argv)
, mApplicationTranslator(NULL)
, mQtGuiTranslator(NULL)
{
	staticMemoryCleaner = new QObject(0); // deleted in SOApplication destructor

	setOrganizationName("Open Education Foundation");
	setOrganizationDomain("oe-f.org");
	setApplicationName(tr("警卫服务"));

	QString version = "V1.1.0";
	if (version.endsWith("."))
		version = version.left(version.length() - 1);
	setApplicationVersion(version);

	QStringList args = arguments();

	mIsVerbose = args.contains("-v")
		|| args.contains("-verbose")
		|| args.contains("verbose")
		|| args.contains("-log")
		|| args.contains("log");


	setupTranslators(args);

	SOResources::resources();

	//SOSettings *settings = SOSettings::settings();

	setStyle("fusion");
	//QString sss = SOPlatformUtils::applicationResourcesDirectory() + "/etc/" + qApp->applicationName() + ".css";
	QString css = SOPlatformUtils::readTextFile(":/SafetyOperation/qss/SafetyOperation.qss");
	if (css.length() > 0)
		qApp->setStyleSheet(css);

	QApplication::setStartDragDistance(8); // default is 4, and is a bit small for tablets

}

SOApplication::~SOApplication()
{
	SOSettings::destroy();

	if (mApplicationTranslator != NULL) {
		delete mApplicationTranslator;
		mApplicationTranslator = NULL;
	}
	if (mQtGuiTranslator != NULL) {
		delete mQtGuiTranslator;
		mQtGuiTranslator = NULL;
	}

	delete staticMemoryCleaner;
	staticMemoryCleaner = 0;
}

QString SOApplication::checkLanguageAvailabilityForSankore(QString &language)
{
	QStringList availableTranslations = SOPlatformUtils::availableTranslations();

	if (availableTranslations.contains(language, Qt::CaseInsensitive))
		return language;
	else {
		if (language.length() > 2) {
			QString shortLanguageCode = language.left(2);

			foreach(const QString &str, availableTranslations) {
				if (str.contains(shortLanguageCode))
					return shortLanguageCode;
			}

		}
	}
	return QString("");
}

void SOApplication::setupTranslators(QStringList args)
{
	QString forcedLanguage("");
	if (args.contains("-lang"))
		forcedLanguage = args.at(args.indexOf("-lang") + 1);

	QString language("");

	if (!forcedLanguage.isEmpty())
		language = checkLanguageAvailabilityForSankore(forcedLanguage);

	if (language.isEmpty()) {
		QString systemLanguage = SOPlatformUtils::systemLanguage();
		language = checkLanguageAvailabilityForSankore(systemLanguage);
	}

	if (language.isEmpty()) {
		language = "zh_CN";
		//fallback if no translation are available
	}
	else {
		mApplicationTranslator = new QTranslator(this);
		mQtGuiTranslator = new QTranslator(this);
		mApplicationTranslator->load(SOPlatformUtils::translationPath(QString("SafetyOperation_"), language));
		installTranslator(mApplicationTranslator);

		QString qtGuiTranslationPath = SOPlatformUtils::translationPath("qt_", language);


		if (!QFile(qtGuiTranslationPath).exists()) {
			qtGuiTranslationPath = SOPlatformUtils::translationPath("qt_", language.left(2));
			if (!QFile(qtGuiTranslationPath).exists())
				qtGuiTranslationPath = "";
		}

		if (!qtGuiTranslationPath.isEmpty()) {
			mQtGuiTranslator->load(qtGuiTranslationPath);
			installTranslator(mQtGuiTranslator);
		}
		else
		{
			qDebug("Qt gui translation in %s is not available", language);
		}

	}

	QLocale::setDefault(QLocale(language));
	qDebug("Running application in:%s", language);
}

int SOApplication::exec()
{
	QPixmapCache::setCacheLimit(1024 * 100);

	QTranslator translator;
	QString strLang = SOSettings::settings()->currentLanguage();
	if ("UI_ZH" == strLang)
	{
		translator.load(QString(":/SafetyOperation/qm/SafetyOperation_zh_CN.qm"));
	}
	else if ("UI_EN" == strLang)
	{
		translator.load(QString(":/SafetyOperation/qm/SafetyOperation_en.qm"));
	}
	QApplication::installTranslator(&translator);

	m_applicationController = new SOApplicationController(0);
	if (NULL != m_applicationController)
	{
		m_applicationController->setTranslator(&translator);
		m_applicationController->showLoginWidget();
	}

	return QApplication::exec();
}

void SOApplication::cleanup()
{
	DELETEPTR(m_applicationController);
}

void SOApplication::closeEvent(QCloseEvent *event)
{
	Q_UNUSED(event);

	closing();
}

void SOApplication::closing()
{
	SOSettings::settings()->closing();

	quit();
}




