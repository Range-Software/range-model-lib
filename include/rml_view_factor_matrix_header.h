#ifndef RML_VIEW_FACTOR_MATRIX_HEADER_H
#define RML_VIEW_FACTOR_MATRIX_HEADER_H

#include <vector>

#include <rbl_version.h>

#include "rml_patch_input.h"

class RViewFactorMatrixHeader
{

    protected:

        //! Version of the file from which the header was read.
        RVersion version;
        //! Patch input.
        std::vector<RPatchInput> patchInput;
        //! Hemicube resolution.
        unsigned int hemicubeResolution;
        //! Number of elements.
        unsigned int nElements;

    private:

        //! Internal initialization function.
        void _init(const RViewFactorMatrixHeader *pViewFactorMatrixHeader = nullptr);

    public:

        //! Constructor.
        RViewFactorMatrixHeader();

        //! Copy constructor.
        RViewFactorMatrixHeader(const RViewFactorMatrixHeader &viewFactorMatrixHeader);

        //! Destructor.
        ~RViewFactorMatrixHeader();

        //! Assignment operator.
        RViewFactorMatrixHeader &operator =(const RViewFactorMatrixHeader &viewFactorMatrixHeader);

        //! Equal operator.
        bool operator ==(const RViewFactorMatrixHeader &viewFactorMatrixHeader);

        //! Not equal operator.
        bool operator !=(const RViewFactorMatrixHeader &viewFactorMatrixHeader);

        //! Allow RFileIO to access private members.
        friend class RFileIO;

        //! Return version of the file from which the header was read.
        //! It is the current version if it was not read from a file.
        const RVersion &getVersion(void) const;

        //! Set version of the file from which the header was read.
        void setVersion(const RVersion &version);

        //! Return const reference to patch input.
        const std::vector<RPatchInput> &getPatchInput(void) const;

        //! Return reference to patch input.
        std::vector<RPatchInput> &getPatchInput(void);

        //! Return hemicube resolution.
        unsigned int getHemicubeResolution(void) const;

        //! Set hemicube resolution.
        void setHemicubeResolution(unsigned int hemicubeResolution);

        //! Return number of elements.
        unsigned int getNElements(void) const;

        //! Set number of elements.
        void setNElements(unsigned int nElements);

        //! Clear header.
        void clear(void);

};

#endif // RML_VIEW_FACTOR_MATRIX_HEADER_H
