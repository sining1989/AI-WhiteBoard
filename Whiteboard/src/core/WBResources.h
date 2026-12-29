#ifndef SORESOURCES_H_
#define SORESOURCES_H_

#include <QtWidgets>

class SOResources : public QObject
{
    Q_OBJECT

public:
	static SOResources* resources();
	QStringList customFontList() { return mCustomFontList; }

private:
    SOResources(QObject* pParent = 0);
    virtual ~SOResources();

    void init();

    static SOResources* sSingleton;

    QStringList mCustomFontList;

public:
    QCursor penCursor;
    QCursor eraserCursor;

};

#endif /* SORESOURCES_H_ */
