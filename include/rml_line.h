#ifndef RML_LINE_H
#define RML_LINE_H

#include <QJsonObject>

#include <vector>

#include "rml_element.h"
#include "rml_element_group.h"

//! Line element group class.
class RLine : public RElementGroup
{

    public:

        //! Default entity name.
        const static QString defaultName;

    private:

        //! Internal initialization function.
        void _init ( const RLine *pLine = nullptr );

    protected:

        //! Line artificial cross area.
        double crossArea;

    public:

        //! Constructor.
        RLine ();

        //! Copy constructor.
        RLine (const RLine &line);

        //! Destructor.
        ~RLine ();

        //! Return line group artificial cross area.
        double getCrossArea ( void ) const;

        //! Set line group artificial cross area.
        void setCrossArea ( double cross_area );

        //! Find line length.
        double findLength(const std::vector<RNode> &nodes, const std::vector<RElement> &elements) const;

        //! Assignment operator.
        RLine & operator = ( const RLine &line );

        //! Create line object from Json.
        static RLine fromJson(const QJsonObject &json);

        //! Create Json from line object.
        QJsonObject toJson() const;

        //! Allow RFileIO to access private members.
        friend class RFileIO;

};

#endif /* RML_LINE_H */
