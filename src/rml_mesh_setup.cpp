#include <algorithm>
#include <utility>

#include "rml_json.h"
#include "rml_mesh_setup.h"

void RMeshSetup::_init(const RMeshSetup *pMeshSetup)
{
    if (pMeshSetup)
    {
        this->variables = pMeshSetup->variables;
        this->minEdgeLength = pMeshSetup->minEdgeLength;
        this->maxEdgeLength = pMeshSetup->maxEdgeLength;
    }
}

RMeshSetup::RMeshSetup()
    : minEdgeLength(0.0)
    , maxEdgeLength(0.0)
{
    this->_init();
}

RMeshSetup::RMeshSetup(const RMeshSetup &meshSetup)
{
    this->_init(&meshSetup);
}

RMeshSetup::~RMeshSetup()
{

}

RMeshSetup &RMeshSetup::operator =(const RMeshSetup &meshSetup)
{
    this->_init(&meshSetup);
    return (*this);
}

const QSet<RVariableType> &RMeshSetup::getVariables() const
{
    return this->variables;
}

QSet<RVariableType> &RMeshSetup::getVariables()
{
    return this->variables;
}

void RMeshSetup::setVariables(const QSet<RVariableType> &variables)
{
    this->variables = variables;
}

double RMeshSetup::getMinEdgeLength() const
{
    return this->minEdgeLength;
}

void RMeshSetup::setMinEdgeLength(double minEdgeLength)
{
    this->minEdgeLength = minEdgeLength;
}

double RMeshSetup::getMaxEdgeLength() const
{
    return this->maxEdgeLength;
}

void RMeshSetup::setMaxEdgeLength(double maxEdgeLength)
{
    this->maxEdgeLength = maxEdgeLength;
}

QString RMeshSetup::toString() const
{
    QString variableCsvList;
    foreach (auto variable, this->variables)
    {
        if (!variableCsvList.isEmpty())
        {
            variableCsvList.append(", ");
        }
        variableCsvList.append(RVariable::getName(variable));
    }
    return "{ Variables: [ " + variableCsvList + " ], Minimum edge length: " + QString::number(this->minEdgeLength) + ", Maximum edge length: " + QString::number(this->maxEdgeLength);
}

RMeshSetup RMeshSetup::fromJson(const QJsonObject &json)
{
    RMeshSetup meshSetup;

    if (const QJsonValue v = json["variables"]; v.isArray())
    {
        const QJsonArray jArray = v.toArray();

        meshSetup.variables.clear();
        for (qsizetype i=0; i<jArray.size(); i++)
        {
            if (jArray.at(i).isString())
            {
                meshSetup.variables.insert(RVariable::getTypeFromId(jArray.at(i).toString()));
            }
        }
    }
    RJson::read(json,"minEdgeLength",meshSetup.minEdgeLength);
    RJson::read(json,"maxEdgeLength",meshSetup.maxEdgeLength);

    return meshSetup;
}

QJsonObject RMeshSetup::toJson() const
{
    QJsonObject jObject;

    // Set has no defined order - sort it to produce the same output each time.
    QList<RVariableType> variableTypes = this->variables.values();
    std::sort(variableTypes.begin(),variableTypes.end());

    QJsonArray jArray;
    for (RVariableType variableType : std::as_const(variableTypes))
    {
        jArray.append(RVariable::getId(variableType));
    }
    jObject["variables"] = jArray;
    jObject["minEdgeLength"] = RJson::fromDouble(this->minEdgeLength);
    jObject["maxEdgeLength"] = RJson::fromDouble(this->maxEdgeLength);

    return jObject;
}
