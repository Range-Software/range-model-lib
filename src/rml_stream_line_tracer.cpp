#include <algorithm>
#include <cmath>

#include "rml_stream_line_tracer.h"

const uint RStreamLineTracer::maxSegments = 100000;
const double RStreamLineTracer::maxRelativeLength = 100.0;

namespace
{
    typedef std::array<double,3> Vector;

    //! Allowed error of one step relative to element size.
    const double stepTolerance = 1.0e-6;
    //! Smallest step relative to element size.
    const double minStep = 1.0e-7;
    //! Cosine of the largest change of direction in one step (10 degrees), keeps the drawn line smooth.
    const double minTurnCosine = 0.984807753;
    //! Barycentric coordinate at which the point is considered to have left the element.
    const double leaveTolerance = 1.0e-10;
    //! Barycentric coordinate under which the point is considered to be on the face.
    const double faceTolerance = 1.0e-7;
    //! Distance from the start relative to element size at which the line is considered to be closed.
    const double closeTolerance = 1.0e-2;
    //! Smallest accepted change of barycentric coordinate along the line at a face, relative to element size.
    const double slopeTolerance = 1.0e-9;
    //! Longest move along a face between two elements relative to element size.
    const double maxSlide = 0.25;
    //! Largest sum of absolute weights with which element vectors are fitted at a node.
    const double maxAmplification = 3.0;
    //! Number of bisections used to locate a point on a step.
    const uint nBisections = 50;
    //! Maximum number of successive moves between elements without any progress.
    const uint maxStalls = 100;

    Vector subtract(const Vector &a, const Vector &b)
    {
        return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};
    }

    double dot(const Vector &a, const Vector &b)
    {
        return a[0]*b[0] + a[1]*b[1] + a[2]*b[2];
    }

    Vector cross(const Vector &a, const Vector &b)
    {
        return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
    }

    double length(const Vector &a)
    {
        return std::sqrt(dot(a,a));
    }

    Vector toVector(const RNode &rNode)
    {
        return {rNode.getX(),rNode.getY(),rNode.getZ()};
    }

    //! Find the longest step between 0 and h for which the condition is not met yet.
    template <typename Condition>
    double bisect(double h, Condition condition)
    {
        double low = 0.0;
        double high = h;
        for (uint i=0;i<nBisections;i++)
        {
            const double middle = 0.5*(low + high);
            if (condition(middle))
            {
                high = middle;
            }
            else
            {
                low = middle;
            }
        }
        return low;
    }
}

RStreamLineTracer::RStreamLineTracer(const RModel &rModel, const RVariable &rVariable)
    : rModel(rModel)
    , rVariable(rVariable)
    , minMagnitude(0.0)
    , maxLength(RStreamLineTracer::findMaxLength(rModel))
{
    double maxMagnitude = 0.0;
    for (uint i=0;i<rVariable.getNValues();i++)
    {
        double magnitude = 0.0;
        for (uint j=0;j<rVariable.getNVectors() && j<3;j++)
        {
            magnitude = std::hypot(magnitude,rVariable.getValue(j,i));
        }
        maxMagnitude = std::max(maxMagnitude,magnitude);
    }
    this->minMagnitude = 1.0e-10 * maxMagnitude;

    if (rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
    {
        this->materialIDs.resize(rModel.getNElements(),RConstants::eod);
        for (uint i=0;i<rModel.getNVolumes();i++)
        {
            // Volumes of the same material share ID of the first one.
            const RVolume &rVolume = rModel.getVolume(i);
            uint materialID = 0;
            while (materialID < i && !rModel.getVolume(materialID).getMaterial().propertiesEqual(rVolume.getMaterial()))
            {
                materialID++;
            }
            for (uint j=0;j<rVolume.size();j++)
            {
                this->materialIDs[rVolume.get(j)] = materialID;
            }
        }
    }
}

double RStreamLineTracer::findMaxLength(const RModel &rModel)
{
    double xMin = 0.0, xMax = 0.0, yMin = 0.0, yMax = 0.0, zMin = 0.0, zMax = 0.0;
    rModel.findNodeLimits(xMin,xMax,yMin,yMax,zMin,zMax);
    return RStreamLineTracer::maxRelativeLength * length({xMax-xMin,yMax-yMin,zMax-zMin});
}

const RStreamLineTracer::Cell *RStreamLineTracer::getCell(uint elementID) const
{
    if (elementID == RConstants::eod)
    {
        return nullptr;
    }
    auto iter = this->cells.find(elementID);
    if (iter == this->cells.end())
    {
        Cell cell;
        if (!this->createCell(elementID,cell))
        {
            cell.elementID = RConstants::eod;
        }
        iter = this->cells.emplace(elementID,cell).first;
    }
    return iter->second.elementID == RConstants::eod ? nullptr : &iter->second;
}

RStreamLineTracer::Vector RStreamLineTracer::findAveragedValue(uint elementID, uint nodeID) const
{
    const Vector node = toVector(this->rModel.getNode(nodeID));
    std::vector<uint> elementIDs(1,elementID);
    for (uint i=0;i<elementIDs.size();i++)
    {
        const std::vector<uint> *pNeighbors = this->rModel.getNeighborIDs(elementIDs[i]);
        if (!pNeighbors)
        {
            continue;
        }
        for (uint neighborID : *pNeighbors)
        {
            if (this->materialIDs[neighborID] == this->materialIDs[elementID]
                && this->rModel.getElement(neighborID).hasNodeId(nodeID)
                && std::find(elementIDs.begin(),elementIDs.end(),neighborID) == elementIDs.end())
            {
                elementIDs.push_back(neighborID);
            }
        }
    }

    // Same weights as in RModel::findSmoothedVariable().
    const uint nElements = uint(elementIDs.size());
    std::vector<Vector> offsets(nElements);
    std::vector<double> weights(nElements);
    Vector meanOffset = {0.0,0.0,0.0};
    double totalWeight = 0.0;
    for (uint i=0;i<nElements;i++)
    {
        Vector center;
        this->rModel.getElement(elementIDs[i]).findCenter(this->rModel.getNodes(),center[0],center[1],center[2]);
        offsets[i] = subtract(center,node);
        weights[i] = 1.0/std::max(length(offsets[i]),RConstants::eps);
        totalWeight += weights[i];
        for (uint j=0;j<3;j++)
        {
            meanOffset[j] += weights[i]*offsets[i][j];
        }
    }
    for (uint i=0;i<nElements;i++)
    {
        weights[i] /= totalWeight;
    }
    for (uint j=0;j<3;j++)
    {
        meanOffset[j] /= totalWeight;
    }

    // Node is usually not in the middle of element centers, which makes plain average inaccurate.
    // Least squares fit of a linear field changes the weights so that linear fields are averaged exactly.
    std::array<Vector,3> C = {Vector{0.0,0.0,0.0},Vector{0.0,0.0,0.0},Vector{0.0,0.0,0.0}};
    for (uint i=0;i<nElements;i++)
    {
        const Vector d = subtract(offsets[i],meanOffset);
        for (uint j=0;j<3;j++)
        {
            for (uint k=0;k<3;k++)
            {
                C[j][k] += weights[i]*d[j]*d[k];
            }
        }
    }
    const Vector c12 = cross(C[1],C[2]);
    const Vector c20 = cross(C[2],C[0]);
    const Vector c01 = cross(C[0],C[1]);
    const double determinant = dot(C[0],c12);
    const double trace = C[0][0] + C[1][1] + C[2][2];
    if (determinant > 1.0e-9*trace*trace*trace)
    {
        Vector slope;
        for (uint j=0;j<3;j++)
        {
            slope[j] = (c12[j]*meanOffset[0] + c20[j]*meanOffset[1] + c01[j]*meanOffset[2])/determinant;
        }
        std::vector<double> fitWeights(nElements);
        double amplification = 0.0;
        for (uint i=0;i<nElements;i++)
        {
            fitWeights[i] = weights[i]*(1.0 - dot(subtract(offsets[i],meanOffset),slope));
            amplification += std::fabs(fitWeights[i]);
        }
        // Few elements around the node could be extrapolated too far, plain average is safer there.
        if (amplification < maxAmplification)
        {
            weights = fitWeights;
        }
    }

    Vector value = {0.0,0.0,0.0};
    for (uint i=0;i<nElements;i++)
    {
        for (uint j=0;j<this->rVariable.getNVectors() && j<3;j++)
        {
            value[j] += weights[i]*this->rVariable.getValue(j,elementIDs[i]);
        }
    }
    return value;
}

bool RStreamLineTracer::createCell(uint elementID, Cell &cell) const
{
    const RElement &rElement = this->rModel.getElement(elementID);
    if (RElement::getLinearType(rElement.getType()) != R_ELEMENT_TETRA1)
    {
        return false;
    }

    std::array<Vector,4> x;
    for (uint i=0;i<4;i++)
    {
        x[i] = toVector(this->rModel.getNode(rElement.getNodeId(i)));
    }
    const Vector e1 = subtract(x[1],x[0]);
    const Vector e2 = subtract(x[2],x[0]);
    const Vector e3 = subtract(x[3],x[0]);

    cell.gradients[1] = cross(e2,e3);
    cell.gradients[2] = cross(e3,e1);
    cell.gradients[3] = cross(e1,e2);
    const double determinant = dot(e1,cell.gradients[1]);
    if (determinant == 0.0)
    {
        return false;
    }
    for (uint i=0;i<3;i++)
    {
        cell.gradients[1][i] /= determinant;
        cell.gradients[2][i] /= determinant;
        cell.gradients[3][i] /= determinant;
        cell.gradients[0][i] = -(cell.gradients[1][i] + cell.gradients[2][i] + cell.gradients[3][i]);
    }

    cell.elementID = elementID;
    cell.origin = x[0];
    cell.size = 0.0;
    for (uint i=0;i<4;i++)
    {
        for (uint j=i+1;j<4;j++)
        {
            cell.size = std::max(cell.size,length(subtract(x[j],x[i])));
        }
    }

    if (this->rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
    {
        cell.values.resize(4);
        for (uint i=0;i<4;i++)
        {
            cell.values[i] = this->findAveragedValue(elementID,rElement.getNodeId(i));
        }
        return true;
    }

    cell.midCorners.resize(RElement::getNMidEdgeNodes(rElement.getType()));
    for (uint i=0;i<cell.midCorners.size();i++)
    {
        RElement::getMidEdgeNodeCorners(rElement.getType(),i,cell.midCorners[i][0],cell.midCorners[i][1]);
    }

    cell.values.assign(rElement.size(),Vector{0.0,0.0,0.0});
    for (uint i=0;i<rElement.size();i++)
    {
        for (uint j=0;j<this->rVariable.getNVectors() && j<3;j++)
        {
            cell.values[i][j] = this->rVariable.getValue(j,rElement.getNodeId(i));
        }
    }
    return true;
}

RStreamLineTracer::Barycentric RStreamLineTracer::findBarycentric(const Cell &cell, const Vector &x)
{
    const Vector d = subtract(x,cell.origin);
    Barycentric L;
    for (uint i=1;i<4;i++)
    {
        L[i] = dot(cell.gradients[i],d);
    }
    L[0] = 1.0 - L[1] - L[2] - L[3];
    return L;
}

RStreamLineTracer::Vector RStreamLineTracer::findValue(const Cell &cell, const Vector &x)
{
    const Barycentric L = RStreamLineTracer::findBarycentric(cell,x);

    Vector value = {0.0,0.0,0.0};
    auto addValue = [&cell,&value](uint position, double weight)
    {
        for (uint j=0;j<3;j++)
        {
            value[j] += weight * cell.values[position][j];
        }
    };

    const uint nMidNodes = uint(cell.midCorners.size());
    for (uint i=0;i<4;i++)
    {
        addValue(i,nMidNodes > 0 ? L[i]*(2.0*L[i]-1.0) : L[i]);
    }
    for (uint i=0;i<nMidNodes;i++)
    {
        addValue(4+i,4.0*L[cell.midCorners[i][0]]*L[cell.midCorners[i][1]]);
    }

    return value;
}

bool RStreamLineTracer::findDirection(const Cell &cell, const Vector &x, Vector &direction) const
{
    direction = RStreamLineTracer::findValue(cell,x);

    const double magnitude = length(direction);
    if (!(magnitude > this->minMagnitude))
    {
        return false;
    }
    for (uint j=0;j<3;j++)
    {
        direction[j] /= magnitude;
    }
    return true;
}

bool RStreamLineTracer::step(const Cell &cell, const Vector &x, double h, Vector &xNext, double &error) const
{
    // Dormand-Prince 5(4), the last row is the fifth order solution.
    static const double a[7][6] = {{0.0,0.0,0.0,0.0,0.0,0.0},
                                   {1.0/5.0,0.0,0.0,0.0,0.0,0.0},
                                   {3.0/40.0,9.0/40.0,0.0,0.0,0.0,0.0},
                                   {44.0/45.0,-56.0/15.0,32.0/9.0,0.0,0.0,0.0},
                                   {19372.0/6561.0,-25360.0/2187.0,64448.0/6561.0,-212.0/729.0,0.0,0.0},
                                   {9017.0/3168.0,-355.0/33.0,46732.0/5247.0,49.0/176.0,-5103.0/18656.0,0.0},
                                   {35.0/384.0,0.0,500.0/1113.0,125.0/192.0,-2187.0/6784.0,11.0/84.0}};
    // Difference between the fifth and the fourth order solution.
    static const double e[7] = {71.0/57600.0,0.0,-71.0/16695.0,71.0/1920.0,-17253.0/339200.0,22.0/525.0,-1.0/40.0};

    std::array<Vector,7> k;
    for (uint i=0;i<7;i++)
    {
        xNext = x;
        for (uint j=0;j<i;j++)
        {
            for (uint l=0;l<3;l++)
            {
                xNext[l] += h * a[i][j] * k[j][l];
            }
        }
        if (!this->findDirection(cell,xNext,k[i]))
        {
            return false;
        }
    }

    Vector difference = {0.0,0.0,0.0};
    for (uint i=0;i<7;i++)
    {
        for (uint l=0;l<3;l++)
        {
            difference[l] += h * e[i] * k[i][l];
        }
    }
    error = length(difference);
    return true;
}

std::vector<const RStreamLineTracer::Cell*> RStreamLineTracer::findCells(const Vector &x, uint elementID) const
{
    // Point can be on an edge or at a node, therefore all elements around it are searched.
    std::vector<const Cell*> foundCells;
    std::vector<uint> elementIDs(1,elementID);
    for (uint i=0;i<elementIDs.size();i++)
    {
        const Cell *pCell = this->getCell(elementIDs[i]);
        if (!pCell)
        {
            continue;
        }
        const Barycentric L = RStreamLineTracer::findBarycentric(*pCell,x);
        if (*std::min_element(L.begin(),L.end()) < -faceTolerance)
        {
            continue;
        }
        foundCells.push_back(pCell);

        const std::vector<uint> *pNeighbors = this->rModel.getNeighborIDs(elementIDs[i]);
        if (!pNeighbors)
        {
            continue;
        }
        for (uint neighborID : *pNeighbors)
        {
            if (std::find(elementIDs.begin(),elementIDs.end(),neighborID) == elementIDs.end())
            {
                elementIDs.push_back(neighborID);
            }
        }
    }
    return foundCells;
}

const RStreamLineTracer::Cell *RStreamLineTracer::findNextCell(const Vector &x, uint elementID) const
{
    const Cell *pBestCell = nullptr;
    double bestSlope = -slopeTolerance;

    for (const Cell *pCell : this->findCells(x,elementID))
    {
        Vector direction;
        if (!this->findDirection(*pCell,x,direction))
        {
            continue;
        }
        // The line must not point out through any face on which the point is.
        const Barycentric L = RStreamLineTracer::findBarycentric(*pCell,x);
        double slope = 1.0;
        for (uint i=0;i<4;i++)
        {
            if (L[i] <= faceTolerance)
            {
                slope = std::min(slope,dot(pCell->gradients[i],direction)*pCell->size);
            }
        }
        if (slope > bestSlope)
        {
            bestSlope = slope;
            pBestCell = pCell;
        }
    }
    return pBestCell;
}

const RStreamLineTracer::Cell *RStreamLineTracer::slide(const Vector &x, uint elementID, Vector &xNext) const
{
    const Cell *pBestCell = nullptr;
    double bestSlope = -slopeTolerance;

    const std::vector<const Cell*> foundCells = this->findCells(x,elementID);
    for (const Cell *pCell : foundCells)
    {
        const Barycentric L = RStreamLineTracer::findBarycentric(*pCell,x);
        for (uint i=0;i<4;i++)
        {
            if (L[i] > faceTolerance)
            {
                continue;
            }
            const Cell *pNeighbor = this->getCell(this->rModel.getNeighbor(pCell->elementID,i));
            if (std::find(foundCells.begin(),foundCells.end(),pNeighbor) == foundCells.end())
            {
                continue;
            }

            // Combination of both vectors which lies in the face.
            const Vector v1 = RStreamLineTracer::findValue(*pCell,x);
            const Vector v2 = RStreamLineTracer::findValue(*pNeighbor,x);
            const double n1 = -dot(v1,pCell->gradients[i]);
            const double n2 = dot(v2,pCell->gradients[i]);
            if (!(n1 > 0.0 && n2 > 0.0))
            {
                continue;
            }
            Vector direction;
            for (uint j=0;j<3;j++)
            {
                direction[j] = (n2*v1[j] + n1*v2[j])/(n1 + n2);
            }
            const double magnitude = length(direction);
            if (!(magnitude > this->minMagnitude))
            {
                continue;
            }

            // Stay in the face and check the vectors again after a part of the element.
            double slope = 1.0;
            double h = maxSlide*pCell->size;
            for (uint j=0;j<4;j++)
            {
                if (j == i)
                {
                    continue;
                }
                const double rate = dot(pCell->gradients[j],direction)/magnitude;
                if (L[j] <= faceTolerance)
                {
                    slope = std::min(slope,rate*pCell->size);
                }
                else if (rate < 0.0)
                {
                    h = std::min(h,-L[j]/rate);
                }
            }
            if (slope > bestSlope)
            {
                bestSlope = slope;
                pBestCell = pCell;
                for (uint j=0;j<3;j++)
                {
                    xNext[j] = x[j] + h*direction[j]/magnitude;
                }
            }
        }
    }
    return pBestCell;
}

RStreamLineTracer::StopReason RStreamLineTracer::trace(uint elementID, RStreamLine &rStreamLine) const
{
    const RR3Vector &rPosition = rStreamLine.getPosition();
    const Vector start = {rPosition[0],rPosition[1],rPosition[2]};

    const Cell *pCell = this->getCell(elementID);
    Vector startDirection;
    if (!pCell)
    {
        return LeftModel;
    }
    if (!this->findDirection(*pCell,start,startDirection))
    {
        return Stagnation;
    }

    const double startSize = pCell->size;
    Vector x = start;
    double h = pCell->size;
    double lineLength = 0.0;
    uint nStalls = 0;
    // Element has to be found if the point can be on a face.
    bool atFace = true;

    auto addSegment = [&rStreamLine,&pCell](const Vector &x1, const Vector &x2)
    {
        RInterpolatedElement iElement;
        iElement.push_back(RInterpolatedNode(pCell->elementID,x1[0],x1[1],x1[2]));
        iElement.push_back(RInterpolatedNode(pCell->elementID,x2[0],x2[1],x2[2]));
        rStreamLine.push_back(iElement);
    };

    while (rStreamLine.size() < RStreamLineTracer::maxSegments && lineLength < this->maxLength)
    {
        if (atFace)
        {
            const uint lastElementID = pCell->elementID;
            pCell = this->findNextCell(x,lastElementID);
            if (!pCell)
            {
                Vector xSlide;
                pCell = this->slide(x,lastElementID,xSlide);
                if (!pCell)
                {
                    return LeftModel;
                }
                const double slideLength = length(subtract(xSlide,x));
                if (slideLength > minStep*pCell->size)
                {
                    addSegment(x,xSlide);
                    nStalls = 0;
                }
                else if (++nStalls > maxStalls)
                {
                    return Stagnation;
                }
                x = xSlide;
                lineLength += slideLength;
                continue;
            }
            atFace = false;
        }
        const Cell &cell = *pCell;

        Vector direction;
        if (!this->findDirection(cell,x,direction))
        {
            return Stagnation;
        }

        // Find step which is accurate enough.
        h = std::min(h,cell.size);
        Vector xNext;
        double hNext = h;
        while (true)
        {
            if (h < minStep*cell.size)
            {
                return Stagnation;
            }
            double error = 0.0;
            Vector directionNext;
            if (!this->step(cell,x,h,xNext,error)
                || !this->findDirection(cell,xNext,directionNext)
                || dot(direction,directionNext) < minTurnCosine)
            {
                h *= 0.5;
                continue;
            }
            const double relativeError = error/(stepTolerance*cell.size);
            const double factor = relativeError > 0.0 ? std::clamp(0.9*std::pow(relativeError,-0.2),0.2,5.0) : 5.0;
            if (relativeError > 1.0)
            {
                h *= factor;
                continue;
            }
            hNext = h * factor;
            break;
        }

        // Shorten the step if it leaves the element.
        const Barycentric L = RStreamLineTracer::findBarycentric(cell,x);
        auto isOutside = [&cell,&L](const Vector &point)
        {
            const Barycentric LPoint = RStreamLineTracer::findBarycentric(cell,point);
            for (uint i=0;i<4;i++)
            {
                if (LPoint[i] < std::min(-leaveTolerance,L[i]))
                {
                    return true;
                }
            }
            return false;
        };
        auto findPoint = [this,&cell,&x](double hPoint)
        {
            Vector point = x;
            double error = 0.0;
            this->step(cell,x,hPoint,point,error);
            return point;
        };

        const bool leaves = isOutside(xNext);
        if (leaves)
        {
            h = bisect(h,[&](double hPoint) { return isOutside(findPoint(hPoint)); });
            xNext = findPoint(h);
        }

        // Line is closed if it passes through the start again in the same direction.
        auto startSide = [&start,&startDirection](const Vector &point)
        {
            return dot(subtract(point,start),startDirection);
        };
        if (rStreamLine.size() > 1 && startSide(x) < 0.0 && startSide(xNext) >= 0.0
            && length(subtract(x,start)) < 2.0*startSize)
        {
            const Vector xClose = findPoint(bisect(h,[&](double hPoint) { return startSide(findPoint(hPoint)) >= 0.0; }));
            if (length(subtract(xClose,start)) < closeTolerance*startSize && dot(direction,startDirection) > 0.0)
            {
                addSegment(x,start);
                return Closed;
            }
        }

        if (h > minStep*cell.size)
        {
            addSegment(x,xNext);
            nStalls = 0;
        }
        else if (++nStalls > maxStalls)
        {
            return Stagnation;
        }
        x = xNext;
        lineLength += h;
        h = hNext;
        atFace = leaves;
    }

    return LimitReached;
}
