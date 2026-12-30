#include <QFileInfo>

#include "rml_file_utils.h"
#include "rml_json.h"
#include "rml_radiation_setup.h"


void RRadiationSetup::_init(const RRadiationSetup *pRadiationSetup)
{
    if (pRadiationSetup)
    {
        this->resolution = pRadiationSetup->resolution;
        this->viewFactorMatrixFile = pRadiationSetup->viewFactorMatrixFile;
    }
}

RRadiationSetup::RRadiationSetup()
    : resolution(R_RADIATION_RESOLUTION_MEDIUM)
{
    this->_init();
}

RRadiationSetup::RRadiationSetup(const RRadiationSetup &radiationSetup)
{
    this->_init(&radiationSetup);
}

RRadiationSetup::~RRadiationSetup()
{

}

RRadiationSetup &RRadiationSetup::operator =(const RRadiationSetup &radiationSetup)
{
    this->_init(&radiationSetup);
    return (*this);
}

RRadiationResolution RRadiationSetup::getResolution(void) const
{
    return this->resolution;
}

void RRadiationSetup::setResolution(const RRadiationResolution &value)
{
    this->resolution = value;
}

const QString &RRadiationSetup::getViewFactorMatrixFile(void) const
{
    return this->viewFactorMatrixFile;
}

void RRadiationSetup::setViewFactorMatrixFile(const QString &viewFactorMatrixFile)
{
    this->viewFactorMatrixFile = viewFactorMatrixFile;
}

QString RRadiationSetup::findRecentViewFactorMatrixFile(const QString &viewFactorMatrixFile, uint timeStep)
{
    if (viewFactorMatrixFile.isEmpty())
    {
        return QString();
    }

    for (uint i=0;i<=timeStep;i++)
    {
        QString fileNameWithTimeStamp = RFileUtils::findFileNameWithTimeStep(viewFactorMatrixFile,timeStep-i);

        if (QFileInfo::exists(fileNameWithTimeStamp))
        {
            return fileNameWithTimeStamp;
        }
    }

    if (QFileInfo::exists(viewFactorMatrixFile))
    {
        return viewFactorMatrixFile;
    }

    return QString();
}

QString RRadiationSetup::getResolutionText(RRadiationResolution resolution)
{
    if (resolution <= R_RADIATION_RESOLUTION_LOW)
    {
        return "Low";
    }
    if (resolution > R_RADIATION_RESOLUTION_LOW && resolution < R_RADIATION_RESOLUTION_HIGH)
    {
        return "Medium";
    }
    if (resolution >= R_RADIATION_RESOLUTION_HIGH)
    {
        return "High";
    }
    return "Unknown";
}

QString RRadiationSetup::toString() const
{
    return "{ Resolution: " + QString::number(this->resolution) + ", View-factor matrix file: " + this->viewFactorMatrixFile + " }";
}

RRadiationSetup RRadiationSetup::fromJson(const QJsonObject &json)
{
    RRadiationSetup radiationSetup;

    if (int value = 0; RJson::read(json,"resolution",value) &&
                       (value == R_RADIATION_RESOLUTION_LOW ||
                        value == R_RADIATION_RESOLUTION_MEDIUM ||
                        value == R_RADIATION_RESOLUTION_HIGH))
    {
        radiationSetup.resolution = RRadiationResolution(value);
    }
    RJson::read(json,"viewFactorMatrixFile",radiationSetup.viewFactorMatrixFile);

    return radiationSetup;
}

QJsonObject RRadiationSetup::toJson() const
{
    QJsonObject jObject;

    jObject["resolution"] = int(this->resolution);
    jObject["viewFactorMatrixFile"] = this->viewFactorMatrixFile;

    return jObject;
}
