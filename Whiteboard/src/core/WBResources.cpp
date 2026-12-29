#include "SOResources.h"

#include "SOApplication.h"
#include "SOSettings.h"
#include "SOPlatformUtils.h"
#include "memcheck.h"


SOResources* SOResources::sSingleton = 0;

SOResources::SOResources(QObject* pParent)
 : QObject(pParent)
{
    // NOOP
}

SOResources::~SOResources()
{
    // NOOP
}

SOResources* SOResources::resources()
{
    if (!sSingleton)
    {
        sSingleton = new SOResources(SOApplication::staticMemoryCleaner);
        sSingleton->init();

    }

    return sSingleton;

}

void SOResources::init()
{
    // Cursors
    penCursor       = QCursor(Qt::CrossCursor);
    //eraserCursor    = QCursor(QPixmap(":/images/cursors/eraser.png"), 5, 25);

}



