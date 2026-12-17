#include <rbl_error.h>

#include "rml_condition_component.h"
#include "rml_json.h"
#include "rml_variable.h"

RConditionComponent::RConditionComponent (RVariableType type) : keyType(R_VARIABLE_TIME), enabled(true)
{
    this->setType (type);
    this->_init ();
} /* RConditionComponent::RConditionComponent */


RConditionComponent::RConditionComponent
                       (const RConditionComponent &conditionComponent)
                                    : RValueTable (conditionComponent)
{
    this->_init (&conditionComponent);
} /* RConditionComponent::RConditionComponent (copy) */


RConditionComponent::~RConditionComponent ()
{
} /* RConditionComponent::~RConditionComponent */


void RConditionComponent::_init
                      (const RConditionComponent *pConditionComponent)
{
    this->keyType = R_VARIABLE_TIME;
    this->RValueTable::setKeyName (RVariable::getName (this->getKeyType()));
    this->RValueTable::setKeyUnits (RVariable::getUnits (this->getKeyType()));
    if (pConditionComponent)
    {
        this->keyType = pConditionComponent->keyType;
        this->type = pConditionComponent->type;
        this->enabled = pConditionComponent->enabled;
    }
} /* RConditionComponent::_init */


RVariableType RConditionComponent::getKeyType (void) const
{
    return this->keyType;
} /* RConditionComponent::get_key_type */


RVariableType RConditionComponent::getType (void) const
{
    return this->type;
} /* RConditionComponent::get_type */


void RConditionComponent::setType (RVariableType type, bool clearContent)
{
    R_ERROR_ASSERT (R_VARIABLE_TYPE_IS_VALID(type));

    this->type = type;
    this->RValueTable::setValueName (RVariable::getName (type));
    this->RValueTable::setValueUnits (RVariable::getUnits (type));
    if (clearContent)
    {
        this->clear ();
        this->add (RVariable::getInitValue (this->getKeyType()),
                   RVariable::getInitValue (this->type));
    }
} /* RConditionComponent::setType */


const QString &RConditionComponent::getName(void) const
{
    return this->getValueName ();
} /* RConditionComponent::get_name */


void RConditionComponent::setName (const QString &name)
{
    this->RValueTable::setValueName (name);
} /* RConditionComponent::set_name */


const QString &RConditionComponent::getUnits(void) const
{
    return this->getValueUnits ();
} /* RConditionComponent::get_units */


void RConditionComponent::setUnits (const QString &units)
{
    this->RValueTable::setValueUnits (units);
} /* RConditionComponent::set_units */


RConditionComponent & RConditionComponent::operator =
                       (const RConditionComponent &conditionComponent)
{
    this->RValueTable::operator = (conditionComponent);
    this->_init (&conditionComponent);
    return (*this);
} /* RConditionComponent::operator = */


RConditionComponent RConditionComponent::fromJson(const QJsonObject &json)
{
    RConditionComponent conditionComponent;

    if (QString typeId; RJson::read(json,"keyType",typeId))
    {
        conditionComponent.keyType = RVariable::getTypeFromId(typeId);
        conditionComponent.RValueTable::setKeyName(RVariable::getName(conditionComponent.keyType));
        conditionComponent.RValueTable::setKeyUnits(RVariable::getUnits(conditionComponent.keyType));
    }
    if (QString typeId; RJson::read(json,"type",typeId))
    {
        conditionComponent.setType(RVariable::getTypeFromId(typeId));
    }
    // Name and units follow the type unless they were changed.
    if (QString name; RJson::read(json,"name",name))
    {
        conditionComponent.RValueTable::setValueName(name);
    }
    if (QString units; RJson::read(json,"units",units))
    {
        conditionComponent.RValueTable::setValueUnits(units);
    }
    RJson::read(json,"enabled",conditionComponent.enabled);
    if (const QJsonValue v = json["table"]; v.isArray())
    {
        const QJsonArray jArray = v.toArray();

        // Drop the initial value set with the type.
        conditionComponent.clear();
        for (qsizetype i=0; i<jArray.size(); i++)
        {
            const QJsonObject jItem = jArray.at(i).toObject();
            double key = 0.0;
            double value = 0.0;
            if (RJson::read(jItem,"key",key) && RJson::read(jItem,"value",value))
            {
                conditionComponent.add(key,value);
            }
        }
    }

    return conditionComponent;
} /* RConditionComponent::fromJson */


QJsonObject RConditionComponent::toJson() const
{
    QJsonObject jObject;

    jObject["keyType"] = RVariable::getId(this->keyType);
    jObject["type"] = RVariable::getId(this->type);
    jObject["name"] = this->getValueName();
    jObject["units"] = this->getValueUnits();
    jObject["enabled"] = this->enabled;
    QJsonArray jArray;
    for (uint i=0;i<this->size();i++)
    {
        QJsonObject jItem;
        jItem["key"] = RJson::fromDouble(this->getKey(i));
        jItem["value"] = RJson::fromDouble(this->getValue(i));

        jArray.append(jItem);
    }
    jObject["table"] = jArray;

    return jObject;
} /* RConditionComponent::toJson */
