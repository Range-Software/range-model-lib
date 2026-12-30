#include "rml_iso.h"
#include "rml_json.h"

const QString RIso::defaultName("ISO");

void RIso::_init(const RIso *pIso)
{
    if (pIso)
    {
        this->variableType = pIso->variableType;
        this->variableValue = pIso->variableValue;
        this->elementGroupIDs = pIso->elementGroupIDs;
    }
}

RIso::RIso()
    : variableType(R_VARIABLE_NONE)
    , variableValue(0.0)
{
    this->name = RIso::defaultName;
    this->_init();
}

RIso::RIso(const RIso &iso)
    : RInterpolatedEntity(iso)
{
    this->_init(&iso);
}

RIso::~RIso()
{
}

RIso &RIso::operator =(const RIso &iso)
{
    this->RInterpolatedEntity::operator = (iso);
    this->_init(&iso);
    return (*this);
}

RVariableType RIso::getVariableType(void) const
{
    return this->variableType;
}

void RIso::setVariableType(RVariableType variableType)
{
    this->variableType = variableType;
}

double RIso::getVariableValue(void) const
{
    return this->variableValue;
}

void RIso::setVariableValue(double variableValue)
{
    this->variableValue = variableValue;
}

const std::vector<uint> &RIso::getElementGroupIDs(void) const
{
    return this->elementGroupIDs;
}

std::vector<uint> &RIso::getElementGroupIDs(void)
{
    return this->elementGroupIDs;
}

bool RIso::addElementGroupID(uint elementGroupID)
{
    if (std::find(this->elementGroupIDs.begin(),this->elementGroupIDs.end(),elementGroupID) != this->elementGroupIDs.end())
    {
        return false;
    }

    this->elementGroupIDs.push_back(elementGroupID);

    std::sort(this->elementGroupIDs.begin(),this->elementGroupIDs.end());

    return true;
}

bool RIso::removeElementGroupID(uint elementGroupID, bool decrement)
{
    bool removed = false;
    std::vector<uint>::iterator iter = std::find(this->elementGroupIDs.begin(),this->elementGroupIDs.end(),elementGroupID);
    if (iter != this->elementGroupIDs.end())
    {
        this->elementGroupIDs.erase(iter);
        removed = true;
    }
    if (decrement)
    {
        for (uint i=0;i<this->elementGroupIDs.size();i++)
        {
            if (this->elementGroupIDs[i] > elementGroupID)
            {
                this->elementGroupIDs[i]--;
            }
        }
    }
    return removed;
}

void RIso::clearElementGroupIDs(void)
{
    this->elementGroupIDs.clear();
}

RIso RIso::fromJson(const QJsonObject &json)
{
    RIso iso;

    static_cast<REntityGroup&>(iso) = REntityGroup::fromJson(json);
    if (!json["name"].isString())
    {
        iso.setName(RIso::defaultName);
    }
    if (QString typeId; RJson::read(json,"variableType",typeId))
    {
        iso.variableType = RVariable::getTypeFromId(typeId);
    }
    RJson::read(json,"variableValue",iso.variableValue);
    RJson::read(json,"elementGroupIDs",iso.elementGroupIDs);

    return iso;
}

QJsonObject RIso::toJson() const
{
    QJsonObject jObject = this->REntityGroup::toJson();

    jObject["variableType"] = RVariable::getId(this->variableType);
    jObject["variableValue"] = RJson::fromDouble(this->variableValue);
    jObject["elementGroupIDs"] = RJson::fromVector(this->elementGroupIDs);

    return jObject;
}
