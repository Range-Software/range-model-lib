#include <rbl_error.h>

#include "rml_json.h"
#include "rml_fluid_setup.h"

static QString turbulenceModelNames [R_TURBULENCE_MODEL_N_TYPES] =
{
    "None (laminar)",
    "Zero-equation",
    "k-epsilon"
};

const double RFluidSetup::defaultTurbulenceIntensity = 0.05;

void RFluidSetup::_init(const RFluidSetup *pFluidSetup)
{
    if (pFluidSetup)
    {
        this->turbulenceModel = pFluidSetup->turbulenceModel;
        this->turbulenceIntensity = pFluidSetup->turbulenceIntensity;
        this->interfaceTracking = pFluidSetup->interfaceTracking;
    }
}

RFluidSetup::RFluidSetup(void)
    : turbulenceModel(R_TURBULENCE_MODEL_NONE)
    , turbulenceIntensity(RFluidSetup::defaultTurbulenceIntensity)
    , interfaceTracking(false)
{
    this->_init();
}

RFluidSetup::RFluidSetup(const RFluidSetup &fluidSetup)
{
    this->_init(&fluidSetup);
}

RFluidSetup::~RFluidSetup(void)
{

}

RFluidSetup &RFluidSetup::operator =(const RFluidSetup &fluidSetup)
{
    this->_init(&fluidSetup);
    return (*this);
}

RTurbulenceModel RFluidSetup::getTurbulenceModel(void) const
{
    return this->turbulenceModel;
}

void RFluidSetup::setTurbulenceModel(RTurbulenceModel turbulenceModel)
{
    R_ERROR_ASSERT(R_TURBULENCE_MODEL_IS_VALID(turbulenceModel));
    this->turbulenceModel = turbulenceModel;
}

double RFluidSetup::getTurbulenceIntensity(void) const
{
    return this->turbulenceIntensity;
}

void RFluidSetup::setTurbulenceIntensity(double turbulenceIntensity)
{
    R_ERROR_ASSERT(RFluidSetup::turbulenceIntensityIsValid(turbulenceIntensity));
    this->turbulenceIntensity = turbulenceIntensity;
}

bool RFluidSetup::turbulenceIntensityIsValid(double turbulenceIntensity)
{
    return (turbulenceIntensity >= 0.0 && turbulenceIntensity <= 1.0);
}

bool RFluidSetup::getInterfaceTracking(void) const
{
    return this->interfaceTracking;
}

void RFluidSetup::setInterfaceTracking(bool interfaceTracking)
{
    this->interfaceTracking = interfaceTracking;
}

QString RFluidSetup::toString() const
{
    return "{ Turbulence model: " + RFluidSetup::getTurbulenceModelName(this->turbulenceModel)
            + ", Turbulence intensity: " + QString::number(this->turbulenceIntensity)
            + ", Interface tracking: " + (this->interfaceTracking ? "true" : "false") + " }";
}

const QString &RFluidSetup::getTurbulenceModelName(RTurbulenceModel turbulenceModel)
{
    R_ERROR_ASSERT(R_TURBULENCE_MODEL_IS_VALID(turbulenceModel));
    return turbulenceModelNames[turbulenceModel];
}

RFluidSetup RFluidSetup::fromJson(const QJsonObject &json)
{
    RFluidSetup fluidSetup;

    if (int value = 0; RJson::read(json,"turbulenceModel",value) && R_TURBULENCE_MODEL_IS_VALID(value))
    {
        fluidSetup.turbulenceModel = RTurbulenceModel(value);
    }

    if (double value = 0.0; RJson::read(json,"turbulenceIntensity",value) && RFluidSetup::turbulenceIntensityIsValid(value))
    {
        fluidSetup.turbulenceIntensity = value;
    }

    RJson::read(json,"interfaceTracking",fluidSetup.interfaceTracking);

    return fluidSetup;
}

QJsonObject RFluidSetup::toJson() const
{
    QJsonObject jObject;

    jObject["turbulenceModel"] = int(this->turbulenceModel);
    jObject["turbulenceIntensity"] = this->turbulenceIntensity;
    jObject["interfaceTracking"] = this->interfaceTracking;

    return jObject;
}
