#include "rml_json.h"
#include "rml_particle_setup.h"

void RParticleSetup::_init(const RParticleSetup *pParticleSetup)
{
    if (pParticleSetup)
    {
        this->maximumSaturation = pParticleSetup->maximumSaturation;
        this->diffusionCoefficient = pParticleSetup->diffusionCoefficient;
    }
}

RParticleSetup::RParticleSetup(void)
    : maximumSaturation(R_PARTICLE_MAXIMUM_SATURATION_UNLIMITED)
    , diffusionCoefficient(0.0)
{
    this->_init();
}

RParticleSetup::RParticleSetup(const RParticleSetup &particleSetup)
{
    this->_init(&particleSetup);
}

RParticleSetup::~RParticleSetup(void)
{

}

RParticleSetup &RParticleSetup::operator =(const RParticleSetup &particleSetup)
{
    this->_init(&particleSetup);
    return (*this);
}

double RParticleSetup::getMaximumSaturation(void) const
{
    return this->maximumSaturation;
}

void RParticleSetup::setMaximumSaturation(double maximumSaturation)
{
    this->maximumSaturation = maximumSaturation;
}

bool RParticleSetup::getSaturationLimited(void) const
{
    return (this->maximumSaturation > 0.0);
}

double RParticleSetup::getDiffusionCoefficient(void) const
{
    return this->diffusionCoefficient;
}

void RParticleSetup::setDiffusionCoefficient(double diffusionCoefficient)
{
    this->diffusionCoefficient = diffusionCoefficient;
}

QString RParticleSetup::toString() const
{
    return "{ Maximum saturation: " + QString::number(this->maximumSaturation)
            + ", Diffusion coefficient: " + QString::number(this->diffusionCoefficient) + " }";
}

RParticleSetup RParticleSetup::fromJson(const QJsonObject &json)
{
    RParticleSetup particleSetup;

    RJson::read(json,"maximumSaturation",particleSetup.maximumSaturation);
    RJson::read(json,"diffusionCoefficient",particleSetup.diffusionCoefficient);

    return particleSetup;
}

QJsonObject RParticleSetup::toJson() const
{
    QJsonObject jObject;

    jObject["maximumSaturation"] = RJson::fromDouble(this->maximumSaturation);
    jObject["diffusionCoefficient"] = RJson::fromDouble(this->diffusionCoefficient);

    return jObject;
}
