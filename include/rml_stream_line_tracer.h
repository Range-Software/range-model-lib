#ifndef RML_STREAM_LINE_TRACER_H
#define RML_STREAM_LINE_TRACER_H

#include <array>
#include <unordered_map>
#include <vector>

#include "rml_model.h"
#include "rml_stream_line.h"

//! Trace stream line of a vector variable through tetrahedral elements.
//! Vectors of an element variable are averaged to element corners. Only connected elements
//! of the same material are averaged, so that real jumps between materials are preserved.
//! Path is integrated by embedded Runge-Kutta (Dormand-Prince 5(4)) method with adaptive step.
//! Each step uses the field of one element only and ends at its face if it would leave it,
//! as the derivative of the field is not continuous across element faces.
class RStreamLineTracer
{

    public:

        //! Reason why the tracing has ended.
        enum StopReason
        {
            LeftModel = 0,  //!< Line has reached the model boundary.
            Stagnation,     //!< Vector is zero or its direction is not defined.
            Closed,         //!< Line has returned to its start.
            LimitReached    //!< Line is too long or has too many segments.
        };

        //! Maximum number of segments of one stream line.
        static const uint maxSegments;
        //! Maximum length of one stream line relative to the diagonal of the model.
        static const double maxRelativeLength;

    private:

        typedef std::array<double,3> Vector;
        typedef std::array<double,4> Barycentric;

        //! Geometry and field of one element.
        struct Cell
        {
            uint elementID = RConstants::eod;
            //! Position of the first node.
            Vector origin;
            //! Gradients of barycentric coordinates.
            std::array<Vector,4> gradients;
            //! Vectors at element nodes, or only at its corners for an element variable.
            std::vector<Vector> values;
            //! Corners between which mid-edge nodes of a second order element lie.
            std::vector<std::array<uint,2>> midCorners;
            //! Length of the longest edge.
            double size = 0.0;
        };

        //! Model.
        const RModel &rModel;
        //! Variable.
        const RVariable &rVariable;
        //! Vectors smaller than this are considered to be zero.
        double minMagnitude;
        //! Maximum length of the line.
        double maxLength;
        //! Material of each element, elements of different materials are not averaged.
        std::vector<uint> materialIDs;
        //! Elements which have already been prepared.
        mutable std::unordered_map<uint,Cell> cells;

    public:

        //! Constructor.
        RStreamLineTracer(const RModel &rModel, const RVariable &rVariable);

        //! Trace line from its start position which is inside of given element.
        StopReason trace(uint elementID, RStreamLine &rStreamLine) const;

        //! Return maximum allowed length of a stream line.
        static double findMaxLength(const RModel &rModel);

    private:

        //! Return prepared element or null pointer if it can not be used.
        const Cell *getCell(uint elementID) const;

        //! Prepare element, return false if it can not be used.
        bool createCell(uint elementID, Cell &cell) const;

        //! Average element vectors around given node, starting from given element.
        Vector findAveragedValue(uint elementID, uint nodeID) const;

        //! Find barycentric coordinates of given point.
        static Barycentric findBarycentric(const Cell &cell, const Vector &x);

        //! Find vector of the field. Field of the element is extrapolated if point is outside of it.
        static Vector findValue(const Cell &cell, const Vector &x);

        //! Find unit vector of the field, return false if the vector is zero.
        bool findDirection(const Cell &cell, const Vector &x, Vector &direction) const;

        //! Make one step and estimate its error. Return false if direction could not be found.
        bool step(const Cell &cell, const Vector &x, double h, Vector &xNext, double &error) const;

        //! Find all elements around given one which contain the point.
        std::vector<const Cell*> findCells(const Vector &x, uint elementID) const;

        //! Among elements which contain the point find the one into which the line continues.
        //! If there is none null pointer is returned.
        const Cell *findNextCell(const Vector &x, uint elementID) const;

        //! Find next point on the face between two elements whose vectors point against each other.
        //! Element with that face is returned or null pointer if there is no such face.
        const Cell *slide(const Vector &x, uint elementID, Vector &xNext) const;

};

#endif /* RML_STREAM_LINE_TRACER_H */
