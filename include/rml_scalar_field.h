#ifndef RML_SCALAR_FIELD_H
#define RML_SCALAR_FIELD_H

#include <QJsonObject>

#include "rml_vector_field.h"

class RScalarField : public RVectorField
{

    public:

        //! Default entity name.
        const static QString defaultName;

    protected:

        //! Minimum point size.
        double minPointSize;
        //! Maximum point size.
        double maxPointSize;

    private:

        //! Internal initialization function.
        void _init ( const RScalarField *pScalarField = nullptr );

    public:

        //! Constructor.
        RScalarField();

        //! Copy constructor.
        RScalarField (const RScalarField &scalarField);

        //! Destructor.
        ~RScalarField ();

        //! Assignment operator.
        RScalarField & operator = ( const RScalarField &scalarField );

        //! Create scalar field object from Json.
        static RScalarField fromJson(const QJsonObject &json);

        //! Create Json from scalar field object.
        QJsonObject toJson() const;

        //! Allow RFileIO to access private members.
        friend class RFileIO;

        //! Return maximum point size;
        double getMaxPointSize(void) const;

        //! Set maximum point size;
        void setMaxPointSize(double maxPointSize);

        //! Return default maximum point size.
        static double getDefaultMaxPointSize(void);

};

#endif // RML_SCALAR_FIELD_H
