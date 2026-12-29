#ifndef RML_STREAM_LINE_H
#define RML_STREAM_LINE_H

#include <QJsonObject>

#include "rml_variable.h"
#include "rml_interpolated_entity.h"

class RStreamLine : public RInterpolatedEntity
{

    public:

        //! Default entity name.
        const static QString defaultName;

        //! Smallest line width in pixels.
        static const uint minLineWidth = 1;
        //! Largest line width in pixels.
        static const uint maxLineWidth = 16;

    protected:

        //! Variable type.
        RVariableType variableType;
        //! Start position.
        RR3Vector position;
        //! Width of the drawn line in pixels.
        uint lineWidth;

    private:

        //! Internal initialization function.
        void _init ( const RStreamLine *pStreamLine = nullptr );

    public:

        //! Constructor.
        RStreamLine();

        //! Copy constructor.
        RStreamLine (const RStreamLine &streamLine);

        //! Destructor.
        ~RStreamLine ();

        //! Assignment operator.
        RStreamLine & operator = ( const RStreamLine &streamLine );

        //! Return variable type.
        RVariableType getVariableType ( void ) const;

        //! Set variable type.
        void setVariableType ( RVariableType variableType );

        //! Return const reference to position vector.
        const RR3Vector & getPosition ( void ) const;

        //! Set position vector.
        void setPosition ( const RR3Vector &position );

        //! Return width of the drawn line in pixels.
        uint getLineWidth ( void ) const;

        //! Set width of the drawn line in pixels.
        //! Value is limited to range from minLineWidth to maxLineWidth.
        void setLineWidth ( uint lineWidth );

        //! Create stream line object from Json.
        static RStreamLine fromJson(const QJsonObject &json);

        //! Create Json from stream line object.
        QJsonObject toJson() const;

        //! Allow RFileIO to access private members.
        friend class RFileIO;

};

#endif /* RML_STREAM_LINE_H */
