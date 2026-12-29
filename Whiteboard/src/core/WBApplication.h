#ifndef SOAPPLICATION_H_
#define SOAPPLICATION_H_

#include <QtWidgets>
#include <QToolBar>
#include <QMenu>

#include "qtsingleapplication.h"

class SOResources;
class SOSettings;
class SOMainWindow; 
class SOVisualizationFrame;
class SOApplicationController;

class SOApplication : public QtSingleApplication
{
    Q_OBJECT

    public:
        SOApplication(const QString &id, int &argc, char **argv);
        virtual ~SOApplication();

        int exec();
		void cleanup();

        static SOApplication* app()
        {
            return static_cast<SOApplication*>qApp;
        }


        static QObject* staticMemoryCleaner;

        bool isVerbose() { return mIsVerbose;}
        void setVerbose(bool verbose){mIsVerbose = verbose;}

    public slots:
          void closeEvent(QCloseEvent *event);


    private slots:
        void closing();

    private:
        void setupTranslators(QStringList args);
        QList<QMenu*> mProtoMenus;
        bool mIsVerbose;
        QString checkLanguageAvailabilityForSankore(QString& language);

    protected:		
        QTranslator* mApplicationTranslator;
        QTranslator* mQtGuiTranslator;
		SOApplicationController *m_applicationController;

};

#endif /* SOAPPLICATION_H_ */
