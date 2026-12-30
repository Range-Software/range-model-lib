#include "rml_element.h"
#include "rml_json.h"
#include "rml_line.h"

const QString RLine::defaultName("Line");

RLine::RLine () : crossArea(0.0)
{
    this->name = RLine::defaultName;
    this->_init ();
} /* RLine::RLine */


RLine::RLine (const RLine &line) : RElementGroup (line)
{
    this->_init (&line);
} /* RLine::RLine */


RLine::~RLine ()
{
} /* RLine::~RLine */


void RLine::_init (const RLine *pLine)
{
    if (pLine)
    {
        this->setCrossArea (pLine->getCrossArea());
    }
} /* RLine::_init */


double RLine::getCrossArea (void) const
{
    return this->crossArea;
} /* RLine::getCrossArea */


void RLine::setCrossArea (double crossArea)
{
    this->crossArea = crossArea;
} /* RLine::setCrossArea */


double RLine::findLength(const std::vector<RNode> &nodes, const std::vector<RElement> &elements) const
{
    double lineLength = 0.0;

    for (uint i=0;i<this->size();i++)
    {
        const RElement &rElement = elements[this->get(i)];

        double elementLength = 0.0;
        if (rElement.findLength(nodes,elementLength))
        {
            lineLength += elementLength;
        }
    }

    return lineLength;
} /* RLine::findLength */


RLine & RLine::operator = (const RLine &line)
{
    this->RElementGroup::operator = (line);
    this->_init (&line);
    return (*this);
} /* RLine::operator = */


RLine RLine::fromJson(const QJsonObject &json)
{
    RLine line;

    static_cast<RElementGroup&>(line) = RElementGroup::fromJson(json);
    if (!json["name"].isString())
    {
        line.setName(RLine::defaultName);
    }
    RJson::read(json,"crossArea",line.crossArea);

    return line;
} /* RLine::fromJson */


QJsonObject RLine::toJson() const
{
    QJsonObject jObject = this->RElementGroup::toJson();

    jObject["crossArea"] = RJson::fromDouble(this->crossArea);

    return jObject;
} /* RLine::toJson */
