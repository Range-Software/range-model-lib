#include "rml_json.h"
#include "rml_scalar_field.h"

const QString RScalarField::defaultName("Scalar field");

void RScalarField::_init(const RScalarField *pScalarField)
{
    if (pScalarField)
    {
        this->minPointSize = pScalarField->minPointSize;
        this->maxPointSize = pScalarField->maxPointSize;
    }
}

RScalarField::RScalarField()
    : minPointSize(0.0)
    , maxPointSize(RScalarField::getDefaultMaxPointSize())
{
    this->name = RScalarField::defaultName;
    this->_init();
}

RScalarField::RScalarField(const RScalarField &scalarField)
    : RVectorField(scalarField)
{
    this->_init(&scalarField);
}

RScalarField::~RScalarField()
{

}

RScalarField &RScalarField::operator =(const RScalarField &scalarField)
{
    this->RVectorField::operator =(scalarField);
    this->_init(&scalarField);
    return (*this);
}

double RScalarField::getMaxPointSize(void) const
{
    return this->maxPointSize;
}

void RScalarField::setMaxPointSize(double maxPointSize)
{
    this->maxPointSize = maxPointSize;
}

double RScalarField::getDefaultMaxPointSize(void)
{
    return 10.0;
}

RScalarField RScalarField::fromJson(const QJsonObject &json)
{
    RScalarField scalarField;

    static_cast<RVectorField&>(scalarField) = RVectorField::fromJson(json);
    if (!json["name"].isString())
    {
        scalarField.setName(RScalarField::defaultName);
    }
    RJson::read(json,"minPointSize",scalarField.minPointSize);
    RJson::read(json,"maxPointSize",scalarField.maxPointSize);

    return scalarField;
}

QJsonObject RScalarField::toJson() const
{
    QJsonObject jObject = this->RVectorField::toJson();

    jObject["minPointSize"] = RJson::fromDouble(this->minPointSize);
    jObject["maxPointSize"] = RJson::fromDouble(this->maxPointSize);

    return jObject;
}
