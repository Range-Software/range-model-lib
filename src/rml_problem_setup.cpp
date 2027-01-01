#include "rml_json.h"
#include "rml_problem_setup.h"

void RProblemSetup::_init(const RProblemSetup *pProblemSetup)
{
    if (pProblemSetup)
    {
        this->restart = pProblemSetup->restart;
        this->radiationSetup = pProblemSetup->radiationSetup;
        this->modalSetup = pProblemSetup->modalSetup;
        this->meshSetup = pProblemSetup->meshSetup;
        this->acousticSetup = pProblemSetup->acousticSetup;
        this->particleSetup = pProblemSetup->particleSetup;
        this->stressSetup = pProblemSetup->stressSetup;
        this->fluidSetup = pProblemSetup->fluidSetup;
    }
}

RProblemSetup::RProblemSetup()
    : restart(false)
{
    this->_init();
}

RProblemSetup::RProblemSetup(const RProblemSetup &problemSetup)
{
    this->_init(&problemSetup);
}

RProblemSetup::~RProblemSetup()
{

}

RProblemSetup &RProblemSetup::operator =(const RProblemSetup &problemSetup)
{
    this->_init(&problemSetup);
    return (*this);
}

bool RProblemSetup::getRestart(void) const
{
    return this->restart;
}

void RProblemSetup::setRestart(bool restart)
{
    this->restart = restart;
}

const RRadiationSetup &RProblemSetup::getRadiationSetup(void) const
{
    return this->radiationSetup;
}

RRadiationSetup &RProblemSetup::getRadiationSetup(void)
{
    return this->radiationSetup;
}

void RProblemSetup::setRadiationSetup(const RRadiationSetup &radiationSetup)
{
    this->radiationSetup = radiationSetup;
}

const RModalSetup &RProblemSetup::getModalSetup(void) const
{
    return this->modalSetup;
}

RModalSetup &RProblemSetup::getModalSetup(void)
{
    return this->modalSetup;
}

void RProblemSetup::setModalSetup(const RModalSetup &modalSetup)
{
    this->modalSetup = modalSetup;
}

const RMeshSetup &RProblemSetup::getMeshSetup() const
{
    return this->meshSetup;
}

RMeshSetup &RProblemSetup::getMeshSetup()
{
    return this->meshSetup;
}

void RProblemSetup::setMeshSetup(const RMeshSetup &meshSetup)
{
    this->meshSetup = meshSetup;
}

const RAcousticSetup &RProblemSetup::getAcousticSetup() const
{
    return this->acousticSetup;
}

RAcousticSetup &RProblemSetup::getAcousticSetup()
{
    return this->acousticSetup;
}

void RProblemSetup::setAcousticSetup(const RAcousticSetup &acousticSetup)
{
    this->acousticSetup = acousticSetup;
}

const RParticleSetup &RProblemSetup::getParticleSetup() const
{
    return this->particleSetup;
}

RParticleSetup &RProblemSetup::getParticleSetup()
{
    return this->particleSetup;
}

void RProblemSetup::setParticleSetup(const RParticleSetup &particleSetup)
{
    this->particleSetup = particleSetup;
}

const RStressSetup &RProblemSetup::getStressSetup() const
{
    return this->stressSetup;
}

RStressSetup &RProblemSetup::getStressSetup()
{
    return this->stressSetup;
}

void RProblemSetup::setStressSetup(const RStressSetup &stressSetup)
{
    this->stressSetup = stressSetup;
}

const RFluidSetup &RProblemSetup::getFluidSetup() const
{
    return this->fluidSetup;
}

RFluidSetup &RProblemSetup::getFluidSetup()
{
    return this->fluidSetup;
}

void RProblemSetup::setFluidSetup(const RFluidSetup &fluidSetup)
{
    this->fluidSetup = fluidSetup;
}

QString RProblemSetup::toString() const
{
    return "{ Restart: " + QString(this->restart?"True":"False")
            + ", Radiation setup: " + this->radiationSetup.toString()
            + ", Modal setup: " + this->modalSetup.toString()
            + ", Mesh setup: " + this->meshSetup.toString()
            + ", Acoustic setup: " + this->acousticSetup.toString()
            + ", Particle setup: " + this->particleSetup.toString()
            + ", Stress setup: " + this->stressSetup.toString()
            + ", Fluid setup: " + this->fluidSetup.toString() + " }";
}

RProblemSetup RProblemSetup::fromJson(const QJsonObject &json)
{
    RProblemSetup problemSetup;

    RJson::read(json,"restart",problemSetup.restart);
    RJson::readObject(json,"radiationSetup",problemSetup.radiationSetup);
    RJson::readObject(json,"modalSetup",problemSetup.modalSetup);
    RJson::readObject(json,"meshSetup",problemSetup.meshSetup);
    RJson::readObject(json,"acousticSetup",problemSetup.acousticSetup);
    RJson::readObject(json,"particleSetup",problemSetup.particleSetup);
    RJson::readObject(json,"stressSetup",problemSetup.stressSetup);
    RJson::readObject(json,"fluidSetup",problemSetup.fluidSetup);

    return problemSetup;
}

QJsonObject RProblemSetup::toJson() const
{
    QJsonObject jObject;

    jObject["restart"] = this->restart;
    jObject["radiationSetup"] = this->radiationSetup.toJson();
    jObject["modalSetup"] = this->modalSetup.toJson();
    jObject["meshSetup"] = this->meshSetup.toJson();
    jObject["acousticSetup"] = this->acousticSetup.toJson();
    jObject["particleSetup"] = this->particleSetup.toJson();
    jObject["stressSetup"] = this->stressSetup.toJson();
    jObject["fluidSetup"] = this->fluidSetup.toJson();

    return jObject;
}
