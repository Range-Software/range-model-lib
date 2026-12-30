#include <array>
#include <cmath>
#include <filesystem>
#include <numeric>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QScopeGuard>
#include <QUuid>
#include <omp.h>
#include <stack>
#include <set>
#include <map>
#include <algorithm>
#include <unordered_map>
#include <float.h>

#include <rbl_error.h>
#include <rbl_gzip.h>
#include <rbl_logger.h>
#include <rbl_progress.h>

#include "rml_model.h"
#include "rml_intersection_search.h"
#include "rml_file_io.h"
#include "rml_file_utils.h"
#include "rml_json.h"
#include "rml_view_factor_matrix.h"
#include "rml_polygon.h"
#include "rml_model_msh.h"
#include "rml_stream_line_tracer.h"

const RVersion RModel::version = RVersion(FILE_MAJOR_VERSION,FILE_MINOR_VERSION,FILE_RELEASE_VERSION);

void RModel::_init (const RModel *pModel)
{
    if (pModel)
    {
        this->name = pModel->name;
        this->description = pModel->description;
        this->nodes = pModel->nodes;
        this->elements = pModel->elements;
        this->points = pModel->points;
        this->lines = pModel->lines;
        this->surfaces = pModel->surfaces;
        this->volumes = pModel->volumes;
        this->vectorFields = pModel->vectorFields;
        this->scalarFields = pModel->scalarFields;
        this->streamLines = pModel->streamLines;
        this->cuts = pModel->cuts;
        this->isos = pModel->isos;
        this->surfaceNeigs = pModel->surfaceNeigs;
        this->volumeNeigs = pModel->volumeNeigs;
        this->modelData = pModel->modelData;
        this->jsonCompact = pModel->jsonCompact;
    }
} /* RModel::_init */


RModel::RModel()
{
    this->_init();
} /* RModel::RModel */


RModel::RModel(const RModel &model)
    : RProblem (model)
    , RResults (model)
{
    this->_init(&model);
} /* RModel::RModel copy */


RModel::RModel(const RModelMsh &modelMsh)
{
    RNode node;
    RElement element;
    RUVector pointBook(modelMsh.pointsAll.getNRows());
    RUVector lineBook(modelMsh.linesAll.getNRows());
    RUVector faceBook(modelMsh.facesAll.getNRows());
    RUVector bodyBook(modelMsh.bodiesAll.getNRows());

    this->_init();

    // Set name and description

    this->setName(modelMsh.title);
    this->setDescription(modelMsh.comment);

    // Convert nodes

    this->RModel::setNNodes(modelMsh.nodes.getNRows());
    for (uint i=0;i<modelMsh.nodes.getNRows();i++)
    {
        node.set(modelMsh.nodes[i][0],modelMsh.nodes[i][1],modelMsh.nodes[i][2]);
        this->setNode(i,node);
    }

    // Convert elements

    this->RModel::setNElements(  modelMsh.pointsAll.getNRows()
                               + modelMsh.linesAll.getNRows()
                               + modelMsh.facesAll.getNRows()
                               + modelMsh.bodiesAll.getNRows());

    uint elNum = 0;
    element.setType(R_ELEMENT_POINT);
    for (uint i=0;i<modelMsh.pointsAll.getNRows();i++)
    {
        pointBook[i] = elNum;
        element.setNodeId(0,uint(modelMsh.pointsAll[i][0]));
        this->setElement(elNum++,element);
    }

    element.setType(R_ELEMENT_TRUSS1);
    for (uint i=0;i<modelMsh.linesAll.getNRows();i++)
    {
        lineBook[i] = elNum;
        element.setNodeId(0,uint(modelMsh.linesAll[i][0]));
        element.setNodeId(1,uint(modelMsh.linesAll[i][1]));
        this->setElement(elNum++,element);
    }

    element.setType(R_ELEMENT_TRI1);
    for (uint i=0;i<modelMsh.facesAll.getNRows();i++)
    {
        faceBook[i] = elNum;
        element.setNodeId(0,uint(modelMsh.facesAll[i][0]));
        element.setNodeId(1,uint(modelMsh.facesAll[i][1]));
        element.setNodeId(2,uint(modelMsh.facesAll[i][2]));
        this->setElement(elNum++,element);
    }

    element.setType(R_ELEMENT_TETRA1);
    for (uint i=0;i<modelMsh.bodiesAll.getNRows();i++)
    {
        bodyBook[i] = elNum;
        element.setNodeId(0,uint(modelMsh.bodiesAll[i][0]));
        element.setNodeId(1,uint(modelMsh.bodiesAll[i][1]));
        element.setNodeId(2,uint(modelMsh.bodiesAll[i][2]));
        element.setNodeId(3,uint(modelMsh.bodiesAll[i][3]));
        this->setElement(elNum++,element);
    }

    // Convert element groups

    this->setNPoints(modelMsh.points.getNRows());
    for (uint i=0;i<modelMsh.points.getNRows();i++)
    {
        RPoint point;
        point.setName(modelMsh.pointsNames[i]);
        point.setVolume(modelMsh.pointsVolume[i]);
        point.resize(uint(modelMsh.points[i][1]));
        for (uint j=0;j<uint(modelMsh.points[i][1]);j++)
        {
            point.set(j,pointBook[uint(modelMsh.points[i][j+2])]);
        }
        this->setPoint(i,point);
    }

    this->setNLines(modelMsh.lines.getNRows());
    for (uint i=0;i<modelMsh.lines.getNRows();i++)
    {
        RLine line;
        line.setName(modelMsh.linesNames[i]);
        line.setCrossArea(modelMsh.linesCarea[i]);
        line.resize(uint(modelMsh.lines[i][1]));
        for (uint j=0;j<uint(modelMsh.lines[i][1]);j++)
        {
            line.set(j,lineBook[uint(modelMsh.lines[i][j+2])]);
        }
        this->setLine(i,line);
    }

    this->setNSurfaces(modelMsh.faces.getNRows());
    for (uint i=0;i<modelMsh.faces.getNRows();i++)
    {
        RSurface surface;
        surface.setName(modelMsh.facesNames[i]);
        surface.setThickness(modelMsh.facesThickness[i]);
        surface.resize(uint(modelMsh.faces[i][1]));
        for (uint j=0;j<uint(modelMsh.faces[i][1]);j++)
        {
            surface.set(j,faceBook[uint(modelMsh.faces[i][j+2])]);
        }
        this->setSurface(i,surface);
    }

    this->setNVolumes(modelMsh.bodies.getNRows());
    for (uint i=0;i<modelMsh.bodies.getNRows();i++)
    {
        RVolume volume;
        volume.setName(modelMsh.bodiesNames[i]);
        volume.resize(uint(modelMsh.bodies[i][1]));
        for (uint j=0;j<uint(modelMsh.bodies[i][1]);j++)
        {
            volume.set(j,bodyBook[uint(modelMsh.bodies[i][j+2])]);
        }
        this->setVolume(i,volume);
    }
} /* RModel::RModel copy - MSH */


RModel::RModel(const RModelStl &modelStl)
{
    this->_init();
    this->setName(modelStl.getName());
    this->setDescription(modelStl.getDescription());
    this->setNNodes(modelStl.getNNodes());
    for (uint i=0;i<this->getNNodes();i++)
    {
        this->setNode(i,modelStl.getNode(i));
    }
    this->setNElements(modelStl.getNElements());
    for (uint i=0;i<this->getNElements();i++)
    {
        this->setElement(i,modelStl.getElement(i));
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        if (this->getSurface(i).getName().isEmpty())
        {
            this->getSurface(i).setName(QString("Surface ") + QString::number(i+1));
        }
    }
} /* RModel::RModel copy - STL */


RModel::RModel(const RModelStep &modelStep)
{
    this->_init();
    this->setName(modelStep.getName());
    this->setDescription(modelStep.getDescription());
    this->setNNodes(modelStep.getNNodes());
    for (uint i=0;i<this->getNNodes();i++)
    {
        this->setNode(i,modelStep.getNode(i));
    }
    this->setNElements(modelStep.getNElements());
    for (uint i=0;i<this->getNElements();i++)
    {
        this->setElement(i,modelStep.getElement(i),false);
        this->addElementToGroup(i,modelStep.getElementBody(i));
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        QString surfaceName = (i < modelStep.getNBodies()) ? modelStep.getBodyName(i) : QString();
        if (surfaceName.isEmpty())
        {
            surfaceName = QString("Surface ") + QString::number(i+1);
        }
        this->getSurface(i).setName(surfaceName);
    }
} /* RModel::RModel copy - STEP */


RModel::RModel(const RModelRaw &modelRaw, const QString &name, const QString &description)
{
    this->_init();
    this->setName(name);
    this->setDescription(description);
    this->setNNodes(modelRaw.getNNodes());
    for (uint i=0;i<this->getNNodes();i++)
    {
        this->setNode(i,modelRaw.getNode(i));
    }
    this->setNElements(modelRaw.getNElements());
    for (uint i=0;i<this->getNElements();i++)
    {
        this->setElement(i,modelRaw.getElement(i));
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        if (this->getSurface(i).getName().isEmpty())
        {
            this->getSurface(i).setName(QString("Surface ") + QString::number(i+1));
        }
    }
} /* RModel::RModel copy - RAW */


RModel::~RModel()
{
} /* RModel::~RModel */


RModel &RModel::operator = (const RModel &model)
{
    this->RProblem::operator = (model);
    this->RResults::operator = (model);
    this->_init (&model);
    return (*this);
} /* RModel::operator = */

void RModel::update(const RModel &rModel)
{
    QMap<REntityGroupType,RUVector> oldEIDMap = this->getEntityIDMap();
//    QMap<REntityGroupType,RUVector> newEIDMap = rModel.getEntityIDMap();


    uint nUpdatePoints = std::min(this->getNPoints(),rModel.getNPoints());
    std::vector<REntityGroupData> updatePointGroupData;
    for (uint i=0;i<nUpdatePoints;i++)
    {
        updatePointGroupData.push_back(this->getPoint(i).getData());
    }

    uint nUpdateLines = std::min(this->getNLines(),rModel.getNLines());
    std::vector<REntityGroupData> updateLineGroupData;
    for (uint i=0;i<nUpdateLines;i++)
    {
        updateLineGroupData.push_back(this->getLine(i).getData());
    }

    uint nUpdateSurfaces = std::min(this->getNSurfaces(),rModel.getNSurfaces());
    std::vector<REntityGroupData> updateSurfaceGroupData;
    for (uint i=0;i<nUpdateSurfaces;i++)
    {
        updateSurfaceGroupData.push_back(this->getSurface(i).getData());
    }

    uint nUpdateVolumes = std::min(this->getNVolumes(),rModel.getNVolumes());
    std::vector<REntityGroupData> updateVolumeGroupData;
    for (uint i=0;i<nUpdateVolumes;i++)
    {
        updateVolumeGroupData.push_back(this->getVolume(i).getData());
    }

    std::vector<RCut> cuts;
    for (uint i=0;i<this->getNCuts();i++)
    {
        cuts.push_back(this->getCut(i));
    }

    std::vector<RIso> isos;
    for (uint i=0;i<this->getNIsos();i++)
    {
        isos.push_back(this->getIso(i));
    }

    std::vector<RStreamLine> streamLines;
    for (uint i=0;i<this->getNStreamLines();i++)
    {
        streamLines.push_back(this->getStreamLine(i));
    }

    std::vector<RScalarField> scalarFields;
    for (uint i=0;i<this->getNScalarFields();i++)
    {
        scalarFields.push_back(this->getScalarField(i));
    }

    std::vector<RVectorField> vectorFields;
    for (uint i=0;i<this->getNVectorFields();i++)
    {
        vectorFields.push_back(this->getVectorField(i));
    }

    uint nUpdateVariables = std::min(this->getNVariables(),rModel.getNVariables());
    std::vector<RVariableData> updateVariableData;
    std::vector<RVariableType> updateVariableType;
    for (uint i=0;i<nUpdateVariables;i++)
    {
        updateVariableData.push_back(this->getVariable(i).getVariableData());
        updateVariableType.push_back(this->getVariable(i).getType());
    }

    RTimeSolver timeSolver(this->getTimeSolver());

    this->operator =(rModel);

    for (uint i=0;i<nUpdatePoints;i++)
    {
        this->getPoint(i).setData(updatePointGroupData[i]);
    }

    for (uint i=0;i<nUpdateLines;i++)
    {
        this->getLine(i).setData(updateLineGroupData[i]);
    }

    for (uint i=0;i<nUpdateSurfaces;i++)
    {
        this->getSurface(i).setData(updateSurfaceGroupData[i]);
    }

    for (uint i=0;i<nUpdateVolumes;i++)
    {
        this->getVolume(i).setData(updateVolumeGroupData[i]);
    }

    this->setNCuts(uint(cuts.size()));
    for (uint i=0;i<this->getNCuts();i++)
    {
        this->setCut(i,cuts[i]);
    }

    this->setNIsos(uint(isos.size()));
    for (uint i=0;i<this->getNIsos();i++)
    {
        this->setIso(i,isos[i]);
    }

    this->setNStreamLines(uint(streamLines.size()));
    for (uint i=0;i<this->getNStreamLines();i++)
    {
        this->setStreamLine(i,streamLines[i]);
    }

    this->setNScalarFields(uint(scalarFields.size()));
    for (uint i=0;i<this->getNScalarFields();i++)
    {
        this->setScalarField(i,scalarFields[i]);
    }

    this->setNVectorFields(uint(vectorFields.size()));
    for (uint i=0;i<this->getNVectorFields();i++)
    {
        this->setVectorField(i,vectorFields[i]);
    }

    for (uint i=0;i<nUpdateVariables;i++)
    {
        if (this->getVariable(i).getType() == updateVariableType[i])
        {
            this->getVariable(i).setVariableData(updateVariableData[i]);
        }
    }

    this->getTimeSolver().setInputNTimeSteps(timeSolver.getInputNTimeSteps());
    this->getTimeSolver().setInputStartTime(timeSolver.getInputStartTime());
    this->getTimeSolver().setInputTimeStepSize(timeSolver.getInputTimeStepSize());
    this->getTimeSolver().setTimes(timeSolver.getTimes());

    this->updateEntityGroupIdReferences(oldEIDMap);
} /* RModel::update */


namespace
{

    //! Key of the Json link file which holds name of the target file.
    //! Link files are not written any more, but the ones which exist can be read.
    const QLatin1StringView jsonLinkKey("link");

    //! Convert element neighbors to Json array.
    QJsonArray neighborsToJson(const std::vector<RUVector> &neighbors)
    {
        QJsonArray jArray;
        for (const RUVector &elementNeighbors : neighbors)
        {
            jArray.append(RJson::fromVector(elementNeighbors));
        }
        return jArray;
    }

    //! Read element neighbors from Json object.
    void readNeighbors(const QJsonObject &json, const char *key, std::vector<RUVector> &neighbors)
    {
        const QJsonArray jArray = json[QLatin1StringView(key)].toArray();

        neighbors.clear();
        neighbors.resize(std::size_t(jArray.size()));
        for (qsizetype i=0; i<jArray.size(); i++)
        {
            RJson::toVector(jArray.at(i),neighbors[std::size_t(i)]);
        }
    }

    //! Return true if there is one list of valid neighbors for each element.
    bool neighborsValid(const std::vector<RUVector> &neighbors, uint nElements)
    {
        return neighbors.size() == nElements &&
               std::all_of(neighbors.begin(),neighbors.end(),[nElements](const RUVector &elementNeighbors)
               {
                   return std::all_of(elementNeighbors.begin(),elementNeighbors.end(),[nElements](uint id) { return id < nElements; });
               });
    }

    //! Throw an error if elements reference nodes which do not exist or their number does not match the element type.
    void checkElementNodes(const RModel &model)
    {
        for (uint i=0;i<model.getNElements();i++)
        {
            const RElement &rElement = model.getElement(i);
            if (rElement.getType() == R_ELEMENT_NONE)
            {
                throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Element #%u has an unknown type.",i);
            }
            if (rElement.size() != RElement::getNNodes(rElement.getType()))
            {
                throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Element #%u has %u nodes instead of %u.",
                             i,rElement.size(),RElement::getNNodes(rElement.getType()));
            }
            for (uint j=0;j<rElement.size();j++)
            {
                if (rElement.getNodeId(j) >= model.getNNodes())
                {
                    throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Element #%u references node #%u which does not exist.",
                                 i,rElement.getNodeId(j));
                }
            }
        }
    }

    //! Throw an error if element groups reference elements which do not exist.
    void checkGroupElements(const RModel &model)
    {
        for (uint i=0;i<model.getNElementGroups();i++)
        {
            const RElementGroup *pElementGroup = model.getElementGroupPtr(i);
            for (uint j=0;j<pElementGroup->size();j++)
            {
                if (pElementGroup->get(j) >= model.getNElements())
                {
                    throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Entity \'%s\' references element #%u which does not exist.",
                                 pElementGroup->getName().toUtf8().constData(),pElementGroup->get(j));
                }
            }
        }
    }

    //! Remove references to element groups which do not exist.
    template <typename T>
    void removeInvalidGroupIDs(std::vector<T> &entities, uint nElementGroups)
    {
        for (T &entity : entities)
        {
            std::vector<uint> &groupIDs = entity.getElementGroupIDs();
            const auto last = std::remove_if(groupIDs.begin(),groupIDs.end(),[nElementGroups](uint id) { return id >= nElementGroups; });
            if (last != groupIDs.end())
            {
                RLogger::warning("Entity \'%s\' references entities which do not exist.\n",entity.getName().toUtf8().constData());
                groupIDs.erase(last,groupIDs.end());
            }
        }
    }

} // namespace


RModel RModel::fromJson(const QJsonObject &json)
{
    RModel model;

    RJson::read(json,"name",model.name);
    RJson::read(json,"description",model.description);
    RJson::readObjects(json,"nodes",model.nodes);
    RJson::readObjects(json,"elements",model.elements);
    RJson::readObjects(json,"points",model.points);
    RJson::readObjects(json,"lines",model.lines);
    RJson::readObjects(json,"surfaces",model.surfaces);
    RJson::readObjects(json,"volumes",model.volumes);
    RJson::readObjects(json,"vectorFields",model.vectorFields);
    RJson::readObjects(json,"scalarFields",model.scalarFields);
    RJson::readObjects(json,"streamLines",model.streamLines);
    RJson::readObjects(json,"cuts",model.cuts);
    RJson::readObjects(json,"isos",model.isos);
    RJson::readObject(json,"data",model.modelData);
    RJson::readObject(json,"problem",static_cast<RProblem&>(model));
    RJson::readObject(json,"results",static_cast<RResults&>(model));
    readNeighbors(json,"surfaceNeighbors",model.surfaceNeigs);
    readNeighbors(json,"volumeNeighbors",model.volumeNeigs);

    return model;
} /* RModel::fromJson */


QJsonObject RModel::toJson() const
{
    QJsonObject jObject;

    jObject["name"] = this->name;
    jObject["description"] = this->description;
    jObject["nodes"] = RJson::fromObjects(this->nodes);
    jObject["elements"] = RJson::fromObjects(this->elements);
    jObject["points"] = RJson::fromObjects(this->points);
    jObject["lines"] = RJson::fromObjects(this->lines);
    jObject["surfaces"] = RJson::fromObjects(this->surfaces);
    jObject["volumes"] = RJson::fromObjects(this->volumes);
    jObject["vectorFields"] = RJson::fromObjects(this->vectorFields);
    jObject["scalarFields"] = RJson::fromObjects(this->scalarFields);
    jObject["streamLines"] = RJson::fromObjects(this->streamLines);
    jObject["cuts"] = RJson::fromObjects(this->cuts);
    jObject["isos"] = RJson::fromObjects(this->isos);
    jObject["data"] = this->modelData.toJson();
    jObject["problem"] = this->RProblem::toJson();
    jObject["results"] = this->RResults::toJson();
    jObject["surfaceNeighbors"] = neighborsToJson(this->surfaceNeigs);
    jObject["volumeNeighbors"] = neighborsToJson(this->volumeNeigs);

    return jObject;
} /* RModel::toJson */


void RModel::read(const QString &fileName)
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    // Limit number of followed links to protect against link cycles.
    const uint maxLinks = 32;
    uint nFiles = 0;

    QString targetFileName(fileName);

    while (!targetFileName.isEmpty())
    {
        if (nFiles++ > maxLinks)
        {
            throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Too many links were followed from the file \'%s\'.",fileName.toUtf8().constData());
        }

        QString ext = RFileUtils::getExtension(targetFileName);

        try
        {
            if (ext == RModel::getDefaultFileExtension(false))
            {
                targetFileName = this->readAscii(targetFileName);
            }
            else if (ext == RModel::getDefaultFileExtension(true))
            {
                targetFileName = this->readBinary(targetFileName);
            }
            else if (RModel::isJsonFileExtension(ext))
            {
                targetFileName = this->readJson(targetFileName);
            }
            else
            {
                throw RError(RError::Type::InvalidFileName,R_ERROR_REF, "Unknown extension \"" + ext + "\".");
            }
        }
        catch (RError &error)
        {
            throw error;
        }
        catch (std::bad_alloc&)
        {
            throw RError(RError::Type::Application,R_ERROR_REF, "Memory allocation failed.");
        }
        catch (const std::exception&x)
        {
            throw RError(RError::Type::Application,R_ERROR_REF, "%s.", typeid(x).name());
        }
        catch (...)
        {
            throw RError(RError::Type::Application,R_ERROR_REF, "Unknown exception.");
        }
    }

    RModelProblemTypeMask modelProblemType = this->checkMesh();
    if (modelProblemType != R_MODEL_PROBLEM_NONE)
    {
        RLogger::warning("Inconsistent mesh was loaded which needs to be repaired.\n");
        if (modelProblemType == R_MODEL_PROBLEM_INVALID_NEIGHBORS)
        {
            RLogger::info("Recalculating element neighbors\n");
            RLogger::indent();
            this->setSurfaceNeighbors(this->findSurfaceNeighbors());
            this->setVolumeNeighbors(this->findVolumeNeighbors());
            RLogger::unindent();
        }
    }
} /* RModel::read */


QString RModel::write(const QString &fileName, bool writeRecordFile) const
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    const QString modelFileName = RFileUtils::getFileNameWithOutTimeStep(fileName);

    uint recordNumber = 0;

    // A harmonic acoustic analysis produces one record per frequency, no matter
    // whether the time solver happens to be enabled.
    if ((this->getProblemTaskTree().getProblemTypeMask() & R_PROBLEM_ACOUSTICS) &&
        this->getProblemSetup().getAcousticSetup().getAnalysisType() == R_ACOUSTIC_ANALYSIS_HARMONIC)
    {
        recordNumber = this->getProblemSetup().getAcousticSetup().getFrequencyIndex() + 1;
    }
    else if (this->getTimeSolver().getEnabled())
    {
        recordNumber = this->getTimeSolver().getCurrentTimeStep() + 1;
    }
    else
    {
        if (this->getProblemTaskTree().getProblemTypeMask() &R_PROBLEM_STRESS_MODAL)
        {
            recordNumber = this->getProblemSetup().getModalSetup().getMode() + 1;
        }
    }

    // Model file is always a whole model, so that it can be opened without its records.
    if (writeRecordFile && recordNumber > 0)
    {
        const QString recordFileName = RFileUtils::getFileNameWithTimeStep(modelFileName,recordNumber);
        this->writeFile(recordFileName);
        if (RModel::copyFile(recordFileName,modelFileName))
        {
            return modelFileName;
        }
    }
    this->writeFile(modelFileName);

    return modelFileName;
} /* RModel::write */


void RModel::writeRecord(const QString &fileName) const
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    this->writeFile(fileName);
} /* RModel::writeRecord */


void RModel::writeFile(const QString &fileName) const
{
    const QString ext = RFileUtils::getExtension(fileName);

    try
    {
        if (ext == RModel::getDefaultFileExtension(false))
        {
            this->writeAscii(fileName);
        }
        else if (ext == RModel::getDefaultFileExtension(true))
        {
            this->writeBinary(fileName);
        }
        else if (RModel::isJsonFileExtension(ext))
        {
            this->writeJson(fileName);
        }
        else
        {
            throw RError(RError::Type::InvalidFileName,R_ERROR_REF, "Unknown extension \"" + ext + "\".");
        }
    }
    catch (RError &error)
    {
        throw error;
    }
    catch (std::bad_alloc&)
    {
        throw RError(RError::Type::Application,R_ERROR_REF, "Memory allocation failed.");
    }
    catch (const std::exception&x)
    {
        throw RError(RError::Type::Application,R_ERROR_REF, "%s.", typeid(x).name());
    }
    catch (...)
    {
        throw RError(RError::Type::Application,R_ERROR_REF, "Unknown exception.");
    }
} /* RModel::writeFile */


bool RModel::copyFile(const QString &fileName, const QString &newFileName)
{
    RLogger::info("Copying file \'%s\' to \'%s\'\n",fileName.toUtf8().constData(),newFileName.toUtf8().constData());

    // Existing file is replaced in one step, so that there is always a file which can be opened.
    const QString tmpFileName = newFileName + "." + QUuid::createUuid().toString(QUuid::Id128) + ".tmp";

    if (QFile::copy(fileName,tmpFileName))
    {
        std::error_code errorCode;
        std::filesystem::rename(QFileInfo(tmpFileName).filesystemAbsoluteFilePath(),
                                QFileInfo(newFileName).filesystemAbsoluteFilePath(),
                                errorCode);
        if (!errorCode)
        {
            return true;
        }
    }
    QFile::remove(tmpFileName);

    return false;
} /* RModel::copyFile */


bool RModel::getJsonCompact() const
{
    return this->jsonCompact;
} /* RModel::getJsonCompact */


void RModel::setJsonCompact(bool jsonCompact)
{
    this->jsonCompact = jsonCompact;
} /* RModel::setJsonCompact */


void RModel::exportTo (RModelMsh &modelMsh) const
{
    modelMsh.clear();
    modelMsh.title = this->getName();
    modelMsh.comment = this->getDescription();
    modelMsh.facesNeighborsComputed = false;
    modelMsh.bodiesNeighborsComputed = false;

    uint nn = this->getNNodes();
    uint ne = this->getNElements();
    uint np = 0;
    uint nl = 0;
    uint nf = 0;
    uint nb = 0;
    uint npg = this->getNPoints();
    uint nlg = this->getNLines();
    uint nfg = this->getNSurfaces();
    uint nbg = this->getNVolumes();

    std::vector<uint> elementIDs(ne);
    const RElement *pElement = nullptr;
    for (uint i=0;i<ne;i++)
    {
        pElement = this->getElementPtr(i);

        if (pElement->getType() == R_ELEMENT_POINT)
        {
            elementIDs[i] = np;
            np++;
        }
        else if (pElement->getType() == R_ELEMENT_TRUSS1 ||
                 pElement->getType() == R_ELEMENT_TRUSS2)
        {
            elementIDs[i] = nl;
            nl++;
        }
        else if (pElement->getType() == R_ELEMENT_TRI1 ||
                 pElement->getType() == R_ELEMENT_TRI2)
        {
            elementIDs[i] = nf;
            nf++;
        }
        else if (RElement::getLinearType(pElement->getType()) == R_ELEMENT_TETRA1)
        {
            elementIDs[i] = nb;
            nb++;
        }
        else
        {
            RLogger::warning("Unsupported element (%u) type \'%s\'\n",i+1,RElement::getName(pElement->getType()).toUtf8().constData());
        }
    }

    uint nppg = 0;
    for (uint i=0;i<npg;i++)
    {
        if (this->getPoint(i).size() > nppg)
        {
            nppg = this->getPoint(i).size();
        }
    }
    uint nlpg = 0;
    for (uint i=0;i<nlg;i++)
    {
        if (this->getLine(i).size() > nlpg)
        {
            nlpg = this->getLine(i).size();
        }
    }
    uint nfpg = 0;
    for (uint i=0;i<nfg;i++)
    {
        if (this->getSurface(i).size() > nfpg)
        {
            nfpg = this->getSurface(i).size();
        }
    }
    uint nbpg = 0;
    for (uint i=0;i<nbg;i++)
    {
        if (this->getVolume(i).size() > nbpg)
        {
            nbpg = this->getVolume(i).size();
        }
    }

    modelMsh.nodes.resize(nn,3);

    modelMsh.pointsAll.resize(np,1);
    modelMsh.points.resize(npg,nlpg+2,-9);
    modelMsh.pointsNames.resize(npg);
    modelMsh.pointsVolume.resize(npg);

    modelMsh.linesAll.resize(nl,2);
    modelMsh.lines.resize(nlg,nlpg+2,-9);
    modelMsh.linesNames.resize(nlg);
    modelMsh.linesCarea.resize(nlg);

    modelMsh.facesAll.resize(nf,3);
    modelMsh.faces.resize(nfg,nfpg+2,-9);
    modelMsh.facesNames.resize(nfg);
    modelMsh.facesThickness.resize(nfg);
    modelMsh.facesNeighbors.resize(nf,3,-9);

    modelMsh.bodiesAll.resize(nb,4);
    modelMsh.bodies.resize(nbg,nbpg+2,-9);
    modelMsh.bodiesNames.resize(nbg);
    modelMsh.bodiesNeighbors.resize(nb,4,-9);

    for (uint i=0;i<nn;i++)
    {
        modelMsh.nodes[i][0] = this->getNode(i).getX();
        modelMsh.nodes[i][1] = this->getNode(i).getY();
        modelMsh.nodes[i][2] = this->getNode(i).getZ();
    }

    uint elementID = 0;
    for (uint i=0;i<this->getNPoints();i++)
    {
        nlpg = 0;
        const RPoint *pPoint = this->getPointPtr(i);
        for (uint j=0;j<pPoint->size();j++)
        {
            elementID = pPoint->get(j);
            pElement = this->getElementPtr(elementID);
            if (pElement->getType() == R_ELEMENT_POINT)
            {
                modelMsh.pointsAll[elementIDs[elementID]][0] = int(pElement->getNodeId(0));
                modelMsh.points[i][nlpg+2] = int(elementIDs[elementID]);
                nlpg++;
            }
        }
        modelMsh.points[i][0] = int(i+1);
        modelMsh.points[i][1] = int(nlpg);
        modelMsh.pointsNames[i] = pPoint->getName();
        modelMsh.pointsVolume[i] = pPoint->getVolume();
    }

    for (uint i=0;i<this->getNLines();i++)
    {
        nlpg = 0;
        const RLine *pLine = this->getLinePtr(i);
        for (uint j=0;j<pLine->size();j++)
        {
            elementID = pLine->get(j);
            pElement = this->getElementPtr(elementID);
            if (pElement->getType() == R_ELEMENT_TRUSS1 ||
                pElement->getType() == R_ELEMENT_TRUSS2)
            {
                modelMsh.linesAll[elementIDs[elementID]][0] = int(pElement->getNodeId(0));
                modelMsh.linesAll[elementIDs[elementID]][1] = int(pElement->getNodeId(1));
                modelMsh.lines[i][nlpg+2] = int(elementIDs[elementID]);
                nlpg++;
            }
        }
        modelMsh.lines[i][0] = int(i+1);
        modelMsh.lines[i][1] = int(nlpg);
        modelMsh.linesNames[i] = pLine->getName();
        modelMsh.linesCarea[i] = pLine->getCrossArea();
    }

    for (uint i=0;i<this->getNSurfaces();i++)
    {
        nfpg = 0;
        const RSurface *pSurface = this->getSurfacePtr(i);
        for (uint j=0;j<pSurface->size();j++)
        {
            elementID = pSurface->get(j);
            pElement = this->getElementPtr(elementID);
            if (pElement->getType() == R_ELEMENT_TRI1 ||
                pElement->getType() == R_ELEMENT_TRI2)
            {
                modelMsh.facesAll[elementIDs[elementID]][0] = int(pElement->getNodeId(0));
                modelMsh.facesAll[elementIDs[elementID]][1] = int(pElement->getNodeId(1));
                modelMsh.facesAll[elementIDs[elementID]][2] = int(pElement->getNodeId(2));
                modelMsh.faces[i][nfpg+2] = int(elementIDs[elementID]);
                nfpg++;
            }
        }
        modelMsh.faces[i][0] = int(i+1);
        modelMsh.faces[i][1] = int(nfpg);
        modelMsh.facesNames[i] = pSurface->getName();
        modelMsh.facesThickness[i] = pSurface->getThickness();
    }

    for (uint i=0;i<this->getNVolumes();i++)
    {
        nbpg = 0;
        const RVolume *pVolume = this->getVolumePtr(i);
        for (uint j=0;j<pVolume->size();j++)
        {
            elementID = pVolume->get(j);
            pElement = this->getElementPtr(elementID);
            if (RElement::getLinearType(pElement->getType()) == R_ELEMENT_TETRA1)
            {
                modelMsh.bodiesAll[elementIDs[elementID]][0] = int(pElement->getNodeId(0));
                modelMsh.bodiesAll[elementIDs[elementID]][1] = int(pElement->getNodeId(1));
                modelMsh.bodiesAll[elementIDs[elementID]][2] = int(pElement->getNodeId(2));
                modelMsh.bodiesAll[elementIDs[elementID]][3] = int(pElement->getNodeId(3));
                modelMsh.bodies[i][nbpg+2] = int(elementIDs[elementID]);
                nbpg++;
            }
        }
        modelMsh.bodies[i][0] = int(i+1);
        modelMsh.bodies[i][1] = int(nbpg);
        modelMsh.bodiesNames[i] = pVolume->getName();
    }
} /* RModel::exportTo */


void RModel::exportTo (RModelRaw &modelRaw) const
{
    modelRaw.clear();

    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        if (rElement.getType() == R_ELEMENT_POINT)
        {
            modelRaw.addPoint(this->getNode(rElement.getNodeId(0)),false);
        }
        else if (rElement.getType() == R_ELEMENT_BEAM1 ||
                 rElement.getType() == R_ELEMENT_BEAM2 ||
                 rElement.getType() == R_ELEMENT_TRUSS1 ||
                 rElement.getType() == R_ELEMENT_TRUSS2)
        {
            modelRaw.addSegment(this->getNode(rElement.getNodeId(0)),
                                this->getNode(rElement.getNodeId(1)),
                                false);
        }
        else if (rElement.getType() == R_ELEMENT_TRI1 ||
                 rElement.getType() == R_ELEMENT_TRI2)
        {
            modelRaw.addTriangle(this->getNode(rElement.getNodeId(0)),
                                 this->getNode(rElement.getNodeId(1)),
                                 this->getNode(rElement.getNodeId(2)),
                                 false);
        }
        else if (rElement.getType() == R_ELEMENT_QUAD1 ||
                 rElement.getType() == R_ELEMENT_QUAD2)
        {
            modelRaw.addQuadrilateral(this->getNode(rElement.getNodeId(0)),
                                      this->getNode(rElement.getNodeId(1)),
                                      this->getNode(rElement.getNodeId(2)),
                                      this->getNode(rElement.getNodeId(3)),
                                      false);
        }
    }
} /* RModel::exportTo */


void RModel::exportTo (RModelStl &modelStl) const
{
    modelStl.clear();
    modelStl.setName(this->getName());
    modelStl.setDescription(this->getDescription());

    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        if (rElement.getType() == R_ELEMENT_TRI1 ||
            rElement.getType() == R_ELEMENT_TRI2)
        {
            modelStl.addTriangle(this->getNode(rElement.getNodeId(0)),
                                 this->getNode(rElement.getNodeId(1)),
                                 this->getNode(rElement.getNodeId(2)),
                                 false);
        }
        if (rElement.getType() == R_ELEMENT_QUAD1 ||
            rElement.getType() == R_ELEMENT_QUAD2)
        {
            modelStl.addTriangle(this->getNode(rElement.getNodeId(0)),
                                 this->getNode(rElement.getNodeId(1)),
                                 this->getNode(rElement.getNodeId(2)),
                                 false);
            modelStl.addTriangle(this->getNode(rElement.getNodeId(0)),
                                 this->getNode(rElement.getNodeId(2)),
                                 this->getNode(rElement.getNodeId(3)),
                                 false);
        }
    }
} /* RModel::exportTo */


void RModel::exportTo (RModelStep &modelStep) const
{
    modelStep.clear();
    modelStep.setName(this->getName());
    modelStep.setDescription(this->getDescription());

    for (uint i=0;i<this->getNNodes();i++)
    {
        modelStep.addNode(this->getNode(i));
    }

    for (uint i=0;i<this->getNSurfaces();i++)
    {
        const RSurface &rSurface = this->getSurface(i);
        uint bodyID = modelStep.addBody(rSurface.getName());
        for (uint j=0;j<rSurface.size();j++)
        {
            const RElement &rElement = this->getElement(rSurface.get(j));
            if (rElement.getType() == R_ELEMENT_TRI1 ||
                rElement.getType() == R_ELEMENT_TRI2)
            {
                modelStep.addBodyTriangle(bodyID,rElement.getNodeId(0),rElement.getNodeId(1),rElement.getNodeId(2));
            }
            if (rElement.getType() == R_ELEMENT_QUAD1 ||
                rElement.getType() == R_ELEMENT_QUAD2)
            {
                modelStep.addBodyTriangle(bodyID,rElement.getNodeId(0),rElement.getNodeId(1),rElement.getNodeId(2));
                modelStep.addBodyTriangle(bodyID,rElement.getNodeId(0),rElement.getNodeId(2),rElement.getNodeId(3));
            }
        }
    }
} /* RModel::exportTo */


QString RModel::getName() const
{
    return this->name;
} /* RModel::getName */


void RModel::setName (const QString &name)
{
    this->name = name;
} /* RModel::setName */


QString RModel::getDescription() const
{
    return this->description;
} /* RModel::getDescription */


void RModel::setDescription (const QString &description)
{
    this->description = description;
} /* RModel::setDescription */


void RModel::addElementToGroup (uint elementID,
                                uint groupID)
{
    R_ERROR_ASSERT (elementID < this->getNElements());

    RElementType elementType = this->getElement(elementID).getType();

    if (R_ELEMENT_TYPE_IS_POINT (elementType))
    {
        if (this->getNPoints() <= groupID)
        {
            this->setNPoints (groupID+1);
        }
        this->getPoint(groupID).add (elementID);
    }
    else if (R_ELEMENT_TYPE_IS_LINE (elementType))
    {
        if (this->getNLines() <= groupID)
        {
            this->setNLines (groupID+1);
        }
        this->getLine(groupID).add (elementID);
    }
    else if (R_ELEMENT_TYPE_IS_SURFACE (elementType))
    {
        if (this->getNSurfaces() <= groupID)
        {
            this->setNSurfaces (groupID+1);
        }
        this->getSurface(groupID).add (elementID);
    }
    else if (R_ELEMENT_TYPE_IS_VOLUME (elementType))
    {
        if (this->getNVolumes() <= groupID)
        {
            this->setNVolumes (groupID+1);
        }
        this->getVolume(groupID).add (elementID);
    }
} /* RModel::addElementToGroup */


void RModel::setProblemTaskTree (const RProblemTaskItem &taskTree)
{
    RProblemTypeMask oldTypeMask = this->getProblemTaskTree().getProblemTypeMask();

    RProblem::setProblemTaskTree(taskTree);

    RProblemTypeMask typeMask = taskTree.getProblemTypeMask();
    // Problems which were not part of the task tree before.
    RProblemTypeMask addedTypeMask = typeMask & ~oldTypeMask;
    RProblemTypeMask conditionTypeMask;
    RElementGroup *pElementGroup = nullptr;

    uint ng = 0;
    uint pos = 0;

    std::vector<REntityGroupType> grpTypes = REntityGroup::getAllTypes();

    for (uint i=0;i<grpTypes.size();i++)
    {
        switch (grpTypes[i])
        {
            case R_ENTITY_GROUP_POINT:
                ng = this->getNPoints();
                break;
            case R_ENTITY_GROUP_LINE:
                ng = this->getNLines();
                break;
            case R_ENTITY_GROUP_SURFACE:
                ng = this->getNSurfaces();
                break;
            case R_ENTITY_GROUP_VOLUME:
                ng = this->getNVolumes();
                break;
            default:
                ng = 0;
                break;
        }
        for (uint j=0;j<ng;j++)
        {
            if (grpTypes[i] == R_ENTITY_GROUP_POINT)
            {
                pElementGroup = this->getPointPtr(j);
            }
            else if (grpTypes[i] == R_ENTITY_GROUP_LINE)
            {
                pElementGroup = this->getLinePtr(j);
            }
            else if (grpTypes[i] == R_ENTITY_GROUP_SURFACE)
            {
                pElementGroup = this->getSurfacePtr(j);
            }
            else if (grpTypes[i] == R_ENTITY_GROUP_VOLUME)
            {
                pElementGroup = this->getVolumePtr(j);
            }
            else
            {
                pElementGroup = nullptr;
                continue;
            }

            // Check all boundary conditions
            pos = 0;
            while (pos < pElementGroup->getNBoundaryConditions())
            {
                conditionTypeMask = RBoundaryCondition::getProblemTypeMask(pElementGroup->getBoundaryCondition(pos).getType());
                if (!(conditionTypeMask &typeMask))
                {
                    pElementGroup->removeBoundaryCondition (pos);
                }
                else
                {
                    pos++;
                }
            }

            // Check all environment conditions
            pos = 0;
            while (pos < pElementGroup->getNEnvironmentConditions())
            {
                conditionTypeMask = REnvironmentCondition::getProblemTypeMask(pElementGroup->getEnvironmentCondition(pos).getType());
                if (!(conditionTypeMask &typeMask))
                {
                    pElementGroup->removeEnvironmentCondition (pos);
                }
                else
                {
                    pos++;
                }
            }

            // Check all initial conditions
            pos = 0;
            while (pos < pElementGroup->getNInitialConditions())
            {
                conditionTypeMask = RInitialCondition::getProblemTypeMask(pElementGroup->getInitialCondition(pos).getType());
                if (!(conditionTypeMask &typeMask))
                {
                    pElementGroup->removeInitialCondition (pos);
                }
                else
                {
                    pos++;
                }
            }

            // Restore default environment conditions needed by newly added
            // problems - they may have been removed together with a problem
            // which was dropped from the task tree before.
            for (REnvironmentConditionType ecType : RElementGroup::getDefaultEnvironmentConditionTypes())
            {
                if ((REnvironmentCondition::getProblemTypeMask(ecType) & addedTypeMask) &&
                    !pElementGroup->hasEnvironmentCondition(ecType))
                {
                    pElementGroup->addEnvironmentCondition(REnvironmentCondition(ecType));
                }
            }
        }
    }
}/* RModel::setProblemTypeMask */


/*********************************************************************
 * Node interface                                                    *
 *********************************************************************/


void RModel::removeVariable(uint position)
{
    RVariableType variableType = this->getVariable(position).getType();
    this->RResults::removeVariable(position);
    this->clearEntityVariableData(variableType);
}/* RModel::removeVariable */


void RModel::removeAllVariables()
{
    this->RResults::removeAllVariables();
    this->clearEntityVariableData();
}/* RModel::removeAllVariables */


/*********************************************************************
 * Node interface                                                    *
 *********************************************************************/


uint RModel::getNNodes() const
{
    return uint(this->nodes.size());
} /* RModel::getNNodes */


void RModel::setNNodes (uint nnodes)
{
    this->nodes.resize(nnodes);
    this->RResults::setNNodes (nnodes);
} /* RModel::setNNodes */


const RNode * RModel::getNodePtr (uint position) const
{
    R_ERROR_ASSERT (position < this->nodes.size());
    return &this->nodes[position];
} /* RModel::get_node_ptr */


RNode * RModel::getNodePtr (uint position)
{
    R_ERROR_ASSERT (position < this->nodes.size());
    return &this->nodes[position];
} /* RModel::get_node_ptr */


const RNode &RModel::getNode (uint position) const
{
    R_ERROR_ASSERT (position < this->nodes.size());
    return this->nodes[position];
} /* RModel::getNode */


RNode &RModel::getNode (uint position)
{
    R_ERROR_ASSERT (position < this->nodes.size());
    return this->nodes[position];
} /* RModel::getNode */


const std::vector<RNode> &RModel::getNodes() const
{
    return this->nodes;
} /* RModel::getNodes */


void RModel::addNode(const RNode &node)
{
    this->nodes.push_back (node);
    this->RResults::addNode(0.0);
} /* RModel::addNode */


void RModel::setNode (uint  position,
                       const RNode  &node)
{
    R_ERROR_ASSERT (position < this->nodes.size());
    this->nodes[position] = node;
} /* RModel::set_node */


void RModel::removeNode(uint position)
{
    R_ERROR_ASSERT (position < this->nodes.size());

    // Loop over all elements and remove each containing the node
    std::vector<uint> eps = this->findElementPositionsByNodeId(position);

    for (std::vector<uint>::reverse_iterator rIterEps = eps.rbegin(); rIterEps != eps.rend(); ++rIterEps)
    {
        // Unused nodes must not be removed here - the node at position itself
        // becomes unused with its last element and would be removed twice.
        this->removeElement(*rIterEps, true, false);
    }

    // Remove node from nodes vector
    std::vector<RNode>::iterator iterNode = this->nodes.begin();
    std::advance (iterNode, position);

    this->nodes.erase (iterNode);
    this->RResults::removeNode (position);

    // Decrease each node ID which is greater then possitin s by one
    for (std::vector<RElement>::iterator iterElement = this->elements.begin();
         iterElement != this->elements.end();
         ++iterElement)
    {
        for (uint i=0;i<iterElement->size();i++)
        {
            uint nodeID = iterElement->getNodeId (i);
            if (nodeID > position)
            {
                iterElement->setNodeId (i, nodeID-1);
            }
        }
    }
} /* RModel::removeNode */


void RModel::removeNodes(const QList<uint> &nodeIDs, bool closeHole)
{
    QList<uint> sortedNodeIDs(nodeIDs);

    std::sort(sortedNodeIDs.begin(),sortedNodeIDs.end());

    for (int i=sortedNodeIDs.size()-1;i>=0;i--)
    {
        RLogger::info("Removing node #%u\n",sortedNodeIDs[i]);

        QList<uint> edgeNodeIds;
        // Surfaces and normals of the removed elements - patch elements are
        // added to the surface of the removed element with the closest normal.
        QList<QPair<uint,RR3Vector>> removedSurfaceElements;
        if (closeHole)
        {
            edgeNodeIds = this->findNodeEdgeRing(sortedNodeIDs[i]);

            std::vector<uint> elementPositions = this->findElementPositionsByNodeId(sortedNodeIDs[i]);
            for (uint elementID : elementPositions)
            {
                if (!R_ELEMENT_TYPE_IS_SURFACE(this->getElement(elementID).getType()))
                {
                    continue;
                }
                for (uint j=0;j<this->getNSurfaces();j++)
                {
                    uint grpPosition;
                    if (this->getSurface(j).findPosition(elementID,&grpPosition))
                    {
                        RR3Vector normal;
                        this->getElement(elementID).findNormal(this->getNodes(),normal[0],normal[1],normal[2]);
                        removedSurfaceElements.append(QPair<uint,RR3Vector>(j,normal));
                        break;
                    }
                }
            }
        }

        for (int j=0;j<edgeNodeIds.size();j++)
        {
            if (edgeNodeIds[j] > sortedNodeIDs[i])
            {
                edgeNodeIds[j]--;
            }
        }

        this->removeNode(sortedNodeIDs[i]);

        if (closeHole)
        {
            std::vector<RNode> edgeNodes;
            edgeNodes.resize(uint(edgeNodeIds.size()));
            for (uint i=0;i<edgeNodes.size();i++)
            {
                edgeNodes[i] = this->getNode(edgeNodeIds[int(i)]);
            }

            if (edgeNodes.size() > 0)
            {
                std::vector<RElement> patchEelements = RPolygon::triangulate(edgeNodes,true);
                for (uint j=0;j<patchEelements.size();j++)
                {
                    for (uint k=0;k<patchEelements[j].size();k++)
                    {
                        patchEelements[j].setNodeId(k,edgeNodeIds[int(patchEelements[j].getNodeId(k))]);
                    }
                    if (removedSurfaceElements.isEmpty())
                    {
                        this->addElement(patchEelements[j]);
                        continue;
                    }
                    RR3Vector normal;
                    patchEelements[j].findNormal(this->getNodes(),normal[0],normal[1],normal[2]);
                    uint surfaceID = removedSurfaceElements.first().first;
                    double minNormalAngle = RConstants::pi;
                    for (const QPair<uint,RR3Vector> &removedSurfaceElement : std::as_const(removedSurfaceElements))
                    {
                        double angle = RR3Vector::angle(normal,removedSurfaceElement.second);
                        if (angle < minNormalAngle)
                        {
                            minNormalAngle = angle;
                            surfaceID = removedSurfaceElement.first;
                        }
                    }
                    this->addElement(patchEelements[j],true,surfaceID);
                }
            }
        }
    }
} /* RModel::removeNodes */


void RModel::mergeNodes(uint position1, uint position2, bool average, bool allowDowngrade)
{
    R_ERROR_ASSERT (position1 != position2);

    uint n1 = (position1 < position2) ? position1 : position2;
    uint n2 = (position1 < position2) ? position2 : position1;

    if (average)
    {
        double x = (this->getNode(n1).getX() + this->getNode(n2).getX())/2.0;
        double y = (this->getNode(n1).getY() + this->getNode(n2).getY())/2.0;
        double z = (this->getNode(n1).getZ() + this->getNode(n2).getZ())/2.0;

        this->getNode(n1).set(x,y,z);
    }

    for (uint i=0;i<this->getNElements();i++)
    {
        this->getElement(i).mergeNodes(n1,n2,allowDowngrade);
    }
    this->removeNode(n2);
} /* RModel::mergeNodes */


std::vector<uint> RModel::findNearNodePositions(const RNode &node, double tolerance) const
{
    double dl;
    const RNode *pNode = nullptr;
    std::vector<uint> nearNodes;

    for (uint i=0;i<this->nodes.size();i++)
    {
        pNode = this->getNodePtr(i);

        dl = pNode->getDistance(node);

        if (dl < tolerance)
        {
            nearNodes.push_back(i);
        }
    }
    return nearNodes;
} /* RModel::findNearNodePositions */


uint RModel::mergeNearNodes(double tolerance)
{
    uint nMerged = 0;
    for (uint i=0;i<this->getNNodes();i++)
    {
        uint nodeID = i+1;
        while (nodeID < this->getNNodes())
        {
            if (this->getNode(i).getDistance(this->getNode(nodeID)) <= tolerance)
            {
                this->mergeNodes(i,nodeID,false,true);
                nMerged++;
                // Do not increment nodeID: after removal the next node has
                // shifted down into the current position.
            }
            else
            {
                nodeID++;
            }
        }
    }

    this->fixElementGroupRelations();
    return nMerged;
} /* RModel::mergeNearNodes */


uint RModel::removeDuplicateElements()
{
    RBVector elementBook(this->getNElements(),false);

    for(int64_t i=0;i<this->getNElements();i++)
    {
        if (elementBook[uint(i)])
        {
            continue;
        }
        const RElement &rElement1 = this->getElement(uint(i));
        for(int64_t j=i+1;j<this->getNElements();j++)
        {
            if (elementBook[uint(j)])
            {
                continue;
            }
            const RElement &rElement2 = this->getElement(uint(j));

            if (rElement1.getType() != rElement2.getType())
            {
                continue;
            }

            bool isEqual = true;
            for (uint k=0;k<rElement2.size();k++)
            {
                if (!rElement1.hasNodeId(rElement2.getNodeId(k)))
                {
                    isEqual = false;
                    break;
                }
            }
            if (isEqual)
            {
                elementBook[uint(j)] = true;
            }
        }
    }

    QList<uint> elementsToRemove;
    elementsToRemove.reserve(int(this->getNElements()));

    for (uint i=0;i<elementBook.size();i++)
    {
        if (elementBook[i])
        {
            elementsToRemove.append(i);
        }
    }

    uint nRemoved = this->getNElements();

    this->removeElements(elementsToRemove,false);

    nRemoved -= this->getNElements();

    return nRemoved;
} /* RModel::removeDuplicateElements */


void RModel::findNodeLimits(double &xmin, double &xmax, double &ymin, double &ymax, double &zmin, double &zmax) const
{
    xmin = xmax = ymin = ymax = zmin = zmax = 0.0;
    for (uint i=0;i<this->nodes.size();i++)
    {
        if (i == 0)
        {
            xmin = xmax = this->getNode(i).getX();
            ymin = ymax = this->getNode(i).getY();
            zmin = zmax = this->getNode(i).getZ();
        }
        xmin = std::min(xmin,this->getNode(i).getX());
        xmax = std::max(xmax,this->getNode(i).getX());
        ymin = std::min(ymin,this->getNode(i).getY());
        ymax = std::max(ymax,this->getNode(i).getY());
        zmin = std::min(zmin,this->getNode(i).getZ());
        zmax = std::max(zmax,this->getNode(i).getZ());
    }
} /* RModel::getNodeLimits */


RLimitBox RModel::findNodeLimits() const
{
    double xmin, xmax, ymin, ymax, zmin, zmax;
    this->findNodeLimits(xmin,xmax,ymin,ymax,zmin,zmax);

    return RLimitBox(xmin,xmax,ymin,ymax,zmin,zmax);
} /* RModel::getNodeLimits */


double RModel::findNodeScale() const
{
    double xmin,xmax,ymin,ymax,zmin,zmax;
    this->findNodeLimits(xmin,xmax,ymin,ymax,zmin,zmax);
    double dx = xmax - xmin;
    double dy = ymax - ymin;
    double dz = zmax - zmin;

    if (dx >= dy &&dx >= dz &&dx != 0.0)
    {
        return 1.0/dx;
    }
    if (dy >= dx &&dy >= dz &&dy != 0.0)
    {
        return 1.0/dy;
    }
    if (dz >= dx &&dz >= dy &&dz != 0.0)
    {
        return 1.0/dz;
    }

    return 1.0;
} /* RModel::getNodeScale */


void RModel::findNodeCenter(double &xc, double &yc, double &zc) const
{
    double xmin,xmax,ymin,ymax,zmin,zmax;

    this->findNodeLimits(xmin,xmax,ymin,ymax,zmin,zmax);

    xc = (xmin + xmax)/2.0;
    yc = (ymin + ymax)/2.0;
    zc = (zmin + zmax)/2.0;
} /* RModel::getNodeCenter */


RStatistics RModel::findNodeDistanceStatistics() const
{
    QMap< QPair<uint,uint> , double > distMap;

    for (uint i=0;i<this->elements.size();i++)
    {
        for (uint j=0;j<this->elements[i].size();j++)
        {
            for (uint k=j+1;k<this->elements[i].size();k++)
            {
                uint n1 = this->elements[i].getNodeId(j);
                uint n2 = this->elements[i].getNodeId(k);
                if (n1 > n2)
                {
                    std::swap(n1,n2);
                }
                QPair<uint,uint> key(n1,n2);
                if (!distMap.contains(key))
                {
                    distMap.insert(key,this->nodes[n1].getDistance(this->nodes[n2]));
                }
            }
        }
    }

    RRVector nodeDist;
    nodeDist.reserve(uint(distMap.size()));

    foreach (double distance, distMap)
    {
        nodeDist.push_back(distance);
    }

    return RStatistics(nodeDist,100,true);
} /* RModel::findNodeDistanceStatistics */


bool RModel::isNodeUsed(uint nodeID) const
{
    for (uint i=0;i<this->getNElements();i++)
    {
        if (this->getElement(i).hasNodeId(nodeID))
        {
            return true;
        }
    }
    return false;
} /* RModel::isNodeUsed */


uint RModel::purgeUnusedNodes()
{
    RLogger::info("Purging unused nodes\n");
    RLogger::indent();

    // Find unused nodes.
    std::vector<uint> nodeBook(this->getNNodes(),RConstants::eod);

//#pragma omp parallel for default(shared)
    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        for (uint j=0;j<rElement.size();j++)
        {
            nodeBook[rElement.getNodeId(j)] = 0;
        }
    }

    // Remove unused nodes.
    uint nn = this->getNNodes();
    for (uint i=0;i<nn;i++)
    {
        uint pos = nn - i - 1;
        if (nodeBook[pos] == RConstants::eod)
        {
            this->nodes.erase(this->nodes.begin()+pos);
            this->RResults::removeNode(pos);
        }
    }

    // Fix node IDs
    uint nNodes = 0;
    for (uint i=0;i<nodeBook.size();i++)
    {
        if (nodeBook[i] != RConstants::eod)
        {
            nodeBook[i] = nNodes++;
        }
    }

//#pragma omp parallel for default(shared)
    for (uint i=0;i<this->getNElements();i++)
    {
        RElement &rElement = this->getElement(i);
        for (uint j=0;j<rElement.size();j++)
        {
            rElement.setNodeId(j,nodeBook[rElement.getNodeId(j)]);
        }
    }
    RLogger::unindent();

    return uint(nodeBook.size()) - nNodes;
} /* RModel::purgeUnusedNodes */


/*********************************************************************
 * Element interface                                                 *
 *********************************************************************/


uint RModel::getNElements (RElementType elementType) const
{
    if (elementType == R_ELEMENT_NONE)
    {
        return uint(this->elements.size());
    }
    uint nElements = 0;
    for (uint i=0;i<this->elements.size();i++)
    {
        if (this->getElement(i).getType() == elementType)
        {
            nElements++;
        }
    }
    return nElements;
} /* RModel::getNElements */


uint RModel::getNElements(REntityGroupType elementGroupType) const
{
    if (elementGroupType == R_ENTITY_GROUP_NONE)
    {
        return uint(this->elements.size());
    }
    uint nElements = 0;
    for (uint i=0;i<this->elements.size();i++)
    {
        if (RElementGroup::getGroupType(this->getElement(i).getType()) == elementGroupType)
        {
            nElements++;
        }
    }
    return nElements;
} /* RModel::getNElements */


void RModel::setNElements (uint nelements)
{
    this->elements.resize(nelements);
    this->RResults::setNElements(nelements);

    for (uint i=0;i<this->elements.size();i++)
    {
        this->elements[i].setType(R_ELEMENT_NONE);
    }
    for (uint i=0;i<this->getNPoints();i++)
    {
        this->getPoint(i).resize(0);
    }
    for (uint i=0;i<this->getNLines();i++)
    {
        this->getLine(i).resize(0);
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        this->getSurface(i).resize(0);
    }
    for (uint i=0;i<this->getNVolumes();i++)
    {
        this->getVolume(i).resize(0);
    }
} /* RModel::getNElements */


const RElement * RModel::getElementPtr (uint position) const
{
    R_ERROR_ASSERT (position < this->elements.size());
    return &this->elements[position];
} /* RModel::getElementPtr */


RElement * RModel::getElementPtr (uint position)
{
    R_ERROR_ASSERT (position < this->elements.size());
    return &this->elements[position];
} /* RModel::getElementPtr */


const RElement &RModel::getElement (uint position) const
{
    R_ERROR_ASSERT (position < this->elements.size());
    return this->elements[position];
} /* RModel::getElement */


RElement &RModel::getElement (uint position)
{
    R_ERROR_ASSERT (position < this->elements.size());
    return this->elements[position];
} /* RModel::getElement */


const std::vector<RElement> &RModel::getElements() const
{
    return this->elements;
} /* RModel::getElements */


std::vector<RElement> &RModel::getElements()
{
    return this->elements;
} /* RModel::getElements */


void RModel::addElement (const RElement &element,
                         bool            addToGroup,
                         uint            groupID)
{
    this->elements.push_back(element);
    this->RResults::addElement(0.0);

    if (addToGroup)
    {
        this->addElementToGroup(this->getNElements()-1,groupID);
    }
    else
    {
        uint oldGroupID = 0;

        if (R_ELEMENT_TYPE_IS_POINT(element.getType()))
        {
            oldGroupID = this->getNPoints();
//            this->volumeNeigs.p
        }
        else if (R_ELEMENT_TYPE_IS_LINE(element.getType()))
        {
            oldGroupID = this->getNLines();
        }
        else if (R_ELEMENT_TYPE_IS_SURFACE(element.getType()))
        {
            oldGroupID = this->getNSurfaces();
            // Following works only for surface elements.
            double minNormalAngle = RConstants::pi;
            const RElement &rElement = this->getElement(this->getNElements()-1);
            RR3Vector en;
            rElement.findNormal(this->getNodes(),en[0],en[1],en[2]);
            for (uint i=0;i<this->getNSurfaces();i++)
            {
                const RSurface &rSurface = this->getSurface(i);
                for (uint j=0;j<rSurface.size();j++)
                {
                    uint elementID = rSurface.get(j);
                    RR3Vector nn;
                    this->getElement(elementID).findNormal(this->getNodes(),nn[0],nn[1],nn[2]);

                    double angle = RR3Vector::angle(en,nn);
                    if (angle < minNormalAngle)
                    {
                        minNormalAngle = angle;
                        oldGroupID = i;
                    }
                }
            }
        }
        else if (R_ELEMENT_TYPE_IS_VOLUME(element.getType()))
        {
            oldGroupID = this->getNVolumes();
        }
        this->addElementToGroup(this->getNElements()-1,oldGroupID);
    }

    // HACK: In case of point and line elements enlarge negbor arrays to avoid costly recalculations.
    if (R_ELEMENT_TYPE_IS_POINT(element.getType()) ||
        R_ELEMENT_TYPE_IS_LINE(element.getType()))
    {
        this->surfaceNeigs.push_back(RUVector());
        this->volumeNeigs.push_back(RUVector());
    }
} /* RModel::addElement */


void RModel::setElement (uint    position,
                         const RElement &element,
                         bool            addToGroup)
{
    R_ERROR_ASSERT (position < this->elements.size());

    REntityGroupType oldType = RElementGroup::getGroupType (this->elements[position].getType());
    REntityGroupType newType = RElementGroup::getGroupType (element.getType());

    this->elements[position] = element;

    if (oldType != newType)
    {
        uint grpPosition;

        // Remove element ID from its current group
        if (oldType == R_ENTITY_GROUP_POINT)
        {
            for (uint i=0;i<this->getNPoints();i++)
            {
                if (this->getPoint(i).findPosition(position,&grpPosition))
                {
                    this->getPoint(i).remove(grpPosition);
                }
            }
        }
        else if (oldType == R_ENTITY_GROUP_LINE)
        {
            for (uint i=0;i<this->getNLines();i++)
            {
                if (this->getLine(i).findPosition(position,&grpPosition))
                {
                    this->getLine(i).remove(grpPosition);
                }
            }
        }
        else if (oldType == R_ENTITY_GROUP_SURFACE)
        {
            for (uint i=0;i<this->getNSurfaces();i++)
            {
                if (this->getSurface(i).findPosition(position,&grpPosition))
                {
                    this->getSurface(i).remove(grpPosition);
                }
            }
        }
        else if (oldType == R_ENTITY_GROUP_VOLUME)
        {
            for (uint i=0;i<this->getNVolumes();i++)
            {
                if (this->getVolume(i).findPosition(position,&grpPosition))
                {
                    this->getVolume(i).remove(grpPosition);
                }
            }
        }

        // Add element ID to its appropriate group
        if (addToGroup)
        {
            this->addElementToGroup (position);
        }
    }
} /* RModel::setElement */


void RModel::removeElement(uint position, bool removeGroups, bool removeUnusedNodes)
{
    R_ERROR_ASSERT (position < this->elements.size());

    if (removeGroups)
    {
        // Remove element from element groups
        RElementType elementType = this->getElement(position).getType();
        uint ePosition;
        for (std::vector<RPoint>::reverse_iterator rIter = this->points.rbegin();rIter != this->points.rend();++rIter)
        {
            if (R_ELEMENT_TYPE_IS_POINT(elementType))
            {
                if (rIter->findPosition(position,&ePosition))
                {
                    rIter->remove(ePosition);
                }
            }
            // Check if element group is empty
            if (rIter->empty())
            {
                // Remove empty element group
                this->points.erase((rIter+1).base());
            }
            else
            {
                // Decrease all element IDs by one which element ID
                // is greater then position of remved element.
                for (uint i=0;i<rIter->size();i++)
                {
                    uint elementID = rIter->get(i);
                    if (elementID > position)
                    {
                        rIter->set(i,elementID-1);
                    }
                }
            }
        }
        for (std::vector<RLine>::reverse_iterator rIter = this->lines.rbegin();rIter != this->lines.rend();++rIter)
        {
            if (R_ELEMENT_TYPE_IS_LINE(elementType))
            {
                if (rIter->findPosition(position,&ePosition))
                {
                    rIter->remove(ePosition);
                }
            }
            // Check if element group is empty
            if (rIter->empty())
            {
                // Remove empty element group
                this->lines.erase((rIter+1).base());
            }
            else
            {
                // Decrease all element IDs by one which element ID
                // is greater then position of removed element.
                for (uint i=0;i<rIter->size();i++)
                {
                    uint elementID = rIter->get(i);
                    if (elementID > position)
                    {
                        rIter->set(i,elementID-1);
                    }
                }
            }
        }
        for (std::vector<RSurface>::reverse_iterator rIter = this->surfaces.rbegin();rIter != this->surfaces.rend();++rIter)
        {
            if (R_ELEMENT_TYPE_IS_SURFACE(elementType))
            {
                if (rIter->findPosition (position, &ePosition))
                {
                    rIter->remove(ePosition);
                }
            }
            // Check if element group is empty
            if (rIter->empty())
            {
                // Remove empty element group
                this->surfaces.erase((rIter+1).base());
            }
            else
            {
                // Decrease all element IDs by one which element ID
                // is greater then position of remved element.
                for (uint i=0;i<rIter->size();i++)
                {
                    uint elementID = rIter->get(i);
                    if (elementID > position)
                    {
                        rIter->set(i,elementID-1);
                    }
                }
            }
        }
        for (std::vector<RVolume>::reverse_iterator rIter = this->volumes.rbegin();rIter != this->volumes.rend();++rIter)
        {
            if (R_ELEMENT_TYPE_IS_VOLUME(elementType))
            {
                if (rIter->findPosition(position,&ePosition))
                {
                    rIter->remove(ePosition);
                }
            }
            // Check if element group is empty
            if (rIter->empty())
            {
                // Remove empty element group
                this->volumes.erase((rIter+1).base());
            }
            else
            {
                // Decrease all element IDs by one which element ID
                // is greater then position of remved element.
                for (uint i=0;i<rIter->size();i++)
                {
                    uint elementID = rIter->get(i);
                    if (elementID > position)
                    {
                        rIter->set(i,elementID-1);
                    }
                }
            }
        }
    }

    // Find which nodes should be removed.
    std::vector<uint> nodesToRemove;
    for (uint i=0;removeUnusedNodes && i<this->getElement(position).size();i++)
    {
        uint nodeID = this->getElement(position).getNodeId(i);
        bool nodeIsUsed = false;
        for (uint j=0;j<this->getNElements() &&!nodeIsUsed;j++)
        {
            if (j == position)
            {
                continue;
            }
            if (this->getElement(j).hasNodeId(nodeID))
            {
                nodeIsUsed = true;
            }
        }
        if (!nodeIsUsed)
        {
            nodesToRemove.push_back(nodeID);
        }
    }
    std::sort(nodesToRemove.begin(),nodesToRemove.end());

    // Remove element from elements vector
    std::vector<RElement>::iterator iter = this->elements.begin();
    std::advance (iter, position);

    this->elements.erase(iter);
    this->RResults::removeElement(position);

    // Remove node
    for (uint i=0;i<nodesToRemove.size();i++)
    {
        uint pos = uint(nodesToRemove.size()) - i - 1;
        this->removeNode(nodesToRemove[pos]);
    }
} /* RModel::removeElement */


void RModel::removeElements(const QList<uint> &elementIDs, bool closeHole)
{
    QList<uint> sortedElementIDs(elementIDs);

    std::sort(sortedElementIDs.begin(),sortedElementIDs.end());

    for (int i=sortedElementIDs.size()-1;i>=0;i--)
    {
//        RLogger::info("Removing element #%u\n",sortedElementIDs[i]);

//        QList<uint> edgeNodeIds;
        if (closeHole)
        {
//            edgeNodeIds = this->findElementEdgeRing(sortedElementIDs[i]);
        }

//        for (int j=0;j<edgeNodeIds.size();j++)
//        {
//            if (edgeNodeIds[j] > sortedElementIDs[i])
//            {
//                edgeNodeIds[j]--;
//            }
//        }

        this->removeElement(sortedElementIDs[i],true);

//        if (closeHole)
//        {
//            std::vector<RNode> edgeNodes;
//            edgeNodes.resize(edgeNodeIds.size());
//            for (uint i=0;i<edgeNodes.size();i++)
//            {
//                edgeNodes[i] = this->getNode(edgeNodeIds[i]);
//            }

//            if (edgeNodes.size() > 0)
//            {
//                std::vector<RElement> patchEelements = RPolygon::triangulate(edgeNodes,true);
//                for (uint j=0;j<patchEelements.size();j++)
//                {
//                    for (uint k=0;k<patchEelements[j].size();k++)
//                    {
//                        patchEelements[j].setNodeId(k,edgeNodeIds[patchEelements[j].getNodeId(k)]);
//                    }
//                    this->addElement(patchEelements[j]);
//                }
//            }
//        }
    }
} /* RModel::removeElements */


std::vector<uint> RModel::findElementPositionsByNodeId(uint nodeID) const
{
    std::vector<uint> elementPositions;
    const RElement *pElement = nullptr;

    R_ERROR_ASSERT (nodeID < this->getNNodes());

    for (uint i=0;i<this->getNElements();i++)
    {
        pElement = this->getElementPtr (i);
        if (pElement->hasNodeId(nodeID))
        {
            elementPositions.push_back(i);
        }
    }
    return elementPositions;
} /* RModel::findElementPositionsByNodeId */


RStatistics RModel::findLineElementSizeStatistics() const
{
    RRVector elementSizes;
    return RStatistics(elementSizes,100,true);
} /* RModel::findLineElementSizeStatistics */


RStatistics RModel::findSurfaceElementSizeStatistics() const
{
    RRVector elementSizes;
    return RStatistics(elementSizes,100,true);
} /* RModel::findSurfaceElementSizeStatistics */


RStatistics RModel::findVolumeElementSizeStatistics() const
{
    RRVector elementSizes;
    return RStatistics(elementSizes,100,true);
} /* RModel::findVolumeElementSizeStatistics */


uint RModel::purgeUnusedElements()
{
    RLogger::info("Purging unused elements\n");
    RLogger::indent();

    uint nElementGroups = this->getNElementGroups();

    RLogger::info("Finding unused elements\n");
    // Find unused elements
    std::vector<uint> elementBook(this->getNElements(),RConstants::eod);

#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(nElementGroups);i++)
    {
        const RElementGroup *pElementGroup = this->getElementGroupPtr(uint(i));
        for (uint j=0;j<pElementGroup->size();j++)
        {
            elementBook[pElementGroup->get(j)] = 0;
        }
    }

    uint nRemoved = this->removeElementsByBook(elementBook);

    RLogger::unindent();

    return nRemoved;
} /* RModel::purgeUnusedElements */


uint RModel::removeElementsByBook(const std::vector<uint> &book)
{
    R_ERROR_ASSERT(book.size() == this->getNElements());

    uint nElementGroups = this->getNElementGroups();
    uint ne = this->getNElements();

    RLogger::info("Removing elements\n");
    RLogger::indent();
    // Remove elements
    std::vector<RElement> elementsNew;
    elementsNew.reserve(ne);
    for (uint i=0;i<ne;i++)
    {
        if (book[i] != RConstants::eod)
        {
            elementsNew.push_back(this->elements[i]);
        }
    }
    this->elements = elementsNew;
    elementsNew.resize(0);
    this->RResults::removeElements(book);
    RLogger::unindent();

    // New element IDs
    std::vector<uint> elementBook(book);
    uint nElements = 0;
    for (uint i=0;i<elementBook.size();i++)
    {
        if (elementBook[i] != RConstants::eod)
        {
            elementBook[i] = nElements++;
        }
    }

    RLogger::info("Fixing element ID references in element groups\n");
    // Fix element ID references in element groups, drop references to removed elements
#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(nElementGroups);i++)
    {
        RElementGroup *pElementGroup = this->getElementGroupPtr(uint(i));
        uint nKept = 0;
        for (uint j=0;j<pElementGroup->size();j++)
        {
            uint elementID = elementBook[pElementGroup->get(j)];
            if (elementID != RConstants::eod)
            {
                pElementGroup->set(nKept++,elementID);
            }
        }
        if (nKept != pElementGroup->size())
        {
            pElementGroup->resize(nKept);
        }
    }

    RLogger::info("Updating surface neighbors\n");
    // Update surface neighbors
    if (this->surfaceNeigs.size() == elementBook.size())
    {
        for (uint i=0;i<this->surfaceNeigs.size();i++)
        {
            RUVector::reverse_iterator riter;
            for (riter=this->surfaceNeigs[i].rbegin();riter!=this->surfaceNeigs[i].rend();++riter)
            {
                uint neigborID = (*riter);
                if (elementBook[neigborID] == RConstants::eod)
                {
                    this->surfaceNeigs[i].erase(--riter.base());
                }
                else
                {
                    (*riter) = elementBook[neigborID];
                }
            }
        }

        std::vector<RUVector> surfaceNeigsNew;
        surfaceNeigsNew.reserve(elementBook.size());

        for (uint i=0;i<uint(elementBook.size());i++)
        {
            if (elementBook[i] != RConstants::eod)
            {
                surfaceNeigsNew.push_back(surfaceNeigs[i]);
            }
        }
        this->surfaceNeigs = surfaceNeigsNew;
        surfaceNeigsNew.resize(0);
    }

    RLogger::info("Updating volume neighbors\n");
    // Update volume neighbors
    if (this->volumeNeigs.size() == elementBook.size())
    {
        for (uint i=0;i<this->volumeNeigs.size();i++)
        {
            RUVector::reverse_iterator riter;
            for (riter=this->volumeNeigs[i].rbegin();riter!=this->volumeNeigs[i].rend();++riter)
            {
                uint neigborID = (*riter);
                if (elementBook[neigborID] == RConstants::eod)
                {
                    this->volumeNeigs[i].erase(--riter.base());
                }
                else
                {
                    (*riter) = elementBook[neigborID];
                }
            }
        }

        std::vector<RUVector> volumeNeigsNew;
        volumeNeigsNew.reserve(elementBook.size());

        for (uint i=0;i<uint(elementBook.size());i++)
        {
            if (elementBook[i] != RConstants::eod)
            {
                volumeNeigsNew.push_back(volumeNeigs[i]);
            }
        }
        this->volumeNeigs = volumeNeigsNew;
        volumeNeigsNew.resize(0);
    }

    return ne - this->getNElements();
} /* RModel::removeElementsByBook */


/*********************************************************************
 * Interpolated element interface                                    *
 *********************************************************************/


const RInterpolatedElement *RModel::getInterpolatedElement(REntityGroupType type, uint entityID, uint elementID) const
{
    switch (type)
    {
        case R_ENTITY_GROUP_CUT:
        {
            return &this->cuts[entityID].at(elementID);
        }
        case R_ENTITY_GROUP_ISO:
        {
            return &this->isos[entityID].at(elementID);
        }
        case R_ENTITY_GROUP_STREAM_LINE:
        {
            return &this->streamLines[entityID].at(elementID);
        }
        default:
        {
            return nullptr;
        }
    }
} /* RModel::purgeUnusedElements */


RInterpolatedElement *RModel::getInterpolatedElement(REntityGroupType type, uint entityID, uint elementID)
{
    switch (type)
    {
        case R_ENTITY_GROUP_CUT:
        {
            return &this->cuts[entityID].at(elementID);
        }
        case R_ENTITY_GROUP_ISO:
        {
            return &this->isos[entityID].at(elementID);
        }
        case R_ENTITY_GROUP_STREAM_LINE:
        {
            return &this->streamLines[entityID].at(elementID);
        }
        default:
        {
            return nullptr;
        }
    }
} /* RModel::purgeUnusedElements */


/*********************************************************************
 * Element group interface                                           *
 *********************************************************************/


uint RModel::getNEntityElements(REntityGroupType entityType) const
{
    uint nElements = 0;

    if (R_ENTITY_GROUP_POINT &entityType)
    {
        for (uint i=0;i<this->getNPoints();i++)
        {
            nElements += this->getPoint(i).size();
        }
    }
    if (R_ENTITY_GROUP_LINE &entityType)
    {
        for (uint i=0;i<this->getNLines();i++)
        {
            nElements += this->getLine(i).size();
        }
    }
    if (R_ENTITY_GROUP_SURFACE &entityType)
    {
        for (uint i=0;i<this->getNSurfaces();i++)
        {
            nElements += this->getSurface(i).size();
        }
    }
    if (R_ENTITY_GROUP_VOLUME &entityType)
    {
        for (uint i=0;i<this->getNVolumes();i++)
        {
            nElements += this->getVolume(i).size();
        }
    }

    return nElements;
} /* RModel::getNEntityElements */


uint RModel::getNElementGroups() const
{
    return this->getNEntityGroups(true);
} /* RModel::getNElementGroups */


uint RModel::getNEntityGroups(bool onlyElements) const
{
    uint nEntityGroups = this->getNPoints() + this->getNLines() + this->getNSurfaces() + this->getNVolumes();;
    if (!onlyElements)
    {
        nEntityGroups += this->getNVectorFields() + this->getNScalarFields() + this->getNStreamLines() + this->getNCuts() + this->getNIsos();
    }
    return nEntityGroups;
} /* RModel::getNEntityGroups */


const RElementGroup *RModel::getElementGroupPtr(uint groupID) const
{
    R_ERROR_ASSERT(groupID < this->getNElementGroups());

    return static_cast<const RElementGroup*>(this->getEntityGroupPtr(groupID,true));
} /* RModel::getElementGroupPtr */


RElementGroup *RModel::getElementGroupPtr(uint groupID)
{
    R_ERROR_ASSERT(groupID < this->getNElementGroups());

    return static_cast<RElementGroup*>(this->getEntityGroupPtr(groupID,true));
} /* RModel::getElementGroupPtr */


const REntityGroup *RModel::getEntityGroupPtr(uint groupID, bool onlyElements) const
{
    R_ERROR_ASSERT(groupID < this->getNEntityGroups());

    uint groupPossition = groupID;
    if (groupPossition < this->getNPoints())
    {
        return this->getPointPtr(groupPossition);
    }

    groupPossition -= this->getNPoints();
    if (groupPossition < this->getNLines())
    {
        return this->getLinePtr(groupPossition);
    }

    groupPossition -= this->getNLines();
    if (groupPossition < this->getNSurfaces())
    {
        return this->getSurfacePtr(groupPossition);
    }

    groupPossition -= this->getNSurfaces();
    if (groupPossition < this->getNVolumes())
    {
        return this->getVolumePtr(groupPossition);
    }

    if (!onlyElements)
    {
        groupPossition -= this->getNVolumes();
        if (groupPossition < this->getNVectorFields())
        {
            return this->getVectorFieldPtr(groupPossition);
        }

        groupPossition -= this->getNVectorFields();
        if (groupPossition < this->getNScalarFields())
        {
            return this->getScalarFieldPtr(groupPossition);
        }

        groupPossition -= this->getNScalarFields();
        if (groupPossition < this->getNStreamLines())
        {
            return this->getStreamLinePtr(groupPossition);
        }

        groupPossition -= this->getNStreamLines();
        if (groupPossition < this->getNCuts())
        {
            return this->getCutPtr(groupPossition);
        }

        groupPossition -= this->getNCuts();
        if (groupPossition < this->getNIsos())
        {
            return this->getIsoPtr(groupPossition);
        }
    }

    return nullptr;
} /* RModel::getEntityGroupPtr */


REntityGroup *RModel::getEntityGroupPtr(uint groupID, bool onlyElements)
{
    R_ERROR_ASSERT(groupID < this->getNEntityGroups());

    uint groupPossition = groupID;
    if (groupPossition < this->getNPoints())
    {
        return this->getPointPtr(groupPossition);
    }

    groupPossition -= this->getNPoints();
    if (groupPossition < this->getNLines())
    {
        return this->getLinePtr(groupPossition);
    }

    groupPossition -= this->getNLines();
    if (groupPossition < this->getNSurfaces())
    {
        return this->getSurfacePtr(groupPossition);
    }

    groupPossition -= this->getNSurfaces();
    if (groupPossition < this->getNVolumes())
    {
        return this->getVolumePtr(groupPossition);
    }

    if (!onlyElements)
    {
        groupPossition -= this->getNVolumes();
        if (groupPossition < this->getNVectorFields())
        {
            return this->getVectorFieldPtr(groupPossition);
        }

        groupPossition -= this->getNVectorFields();
        if (groupPossition < this->getNScalarFields())
        {
            return this->getScalarFieldPtr(groupPossition);
        }

        groupPossition -= this->getNScalarFields();
        if (groupPossition < this->getNStreamLines())
        {
            return this->getStreamLinePtr(groupPossition);
        }

        groupPossition -= this->getNStreamLines();
        if (groupPossition < this->getNCuts())
        {
            return this->getCutPtr(groupPossition);
        }

        groupPossition -= this->getNCuts();
        if (groupPossition < this->getNIsos())
        {
            return this->getIsoPtr(groupPossition);
        }
    }

    return nullptr;
} /* RModel::getEntityGroupPtr */


REntityGroupType RModel::getEntityGroupType(uint groupID, bool onlyElements) const
{
    R_ERROR_ASSERT(groupID < this->getNEntityGroups());

    uint groupPossition = groupID;
    if (groupPossition < this->getNPoints())
    {
        return R_ENTITY_GROUP_POINT;
    }

    groupPossition -= this->getNPoints();
    if (groupPossition < this->getNLines())
    {
        return R_ENTITY_GROUP_LINE;
    }

    groupPossition -= this->getNLines();
    if (groupPossition < this->getNSurfaces())
    {
        return R_ENTITY_GROUP_SURFACE;
    }

    groupPossition -= this->getNSurfaces();
    if (groupPossition < this->getNVolumes())
    {
        return R_ENTITY_GROUP_VOLUME;
    }

    if (!onlyElements)
    {
        groupPossition -= this->getNVolumes();
        if (groupPossition < this->getNVectorFields())
        {
            return R_ENTITY_GROUP_VECTOR_FIELD;
        }

        groupPossition -= this->getNVectorFields();
        if (groupPossition < this->getNScalarFields())
        {
            return R_ENTITY_GROUP_SCALAR_FIELD;
        }

        groupPossition -= this->getNScalarFields();
        if (groupPossition < this->getNStreamLines())
        {
            return R_ENTITY_GROUP_STREAM_LINE;
        }

        groupPossition -= this->getNStreamLines();
        if (groupPossition < this->getNCuts())
        {
            return R_ENTITY_GROUP_CUT;
        }

        groupPossition -= this->getNCuts();
        if (groupPossition < this->getNIsos())
        {
            return R_ENTITY_GROUP_ISO;
        }
    }

    return R_ENTITY_GROUP_NONE;
} /* RModel::getEntityGroupType */


uint RModel::getEntityGroupPosition(uint groupID, bool onlyElements) const
{
    R_ERROR_ASSERT(groupID < this->getNEntityGroups());

    uint groupPossition = groupID;
    if (groupPossition < this->getNPoints())
    {
        return groupPossition;
    }

    groupPossition -= this->getNPoints();
    if (groupPossition < this->getNLines())
    {
        return groupPossition;
    }

    groupPossition -= this->getNLines();
    if (groupPossition < this->getNSurfaces())
    {
        return groupPossition;
    }

    groupPossition -= this->getNSurfaces();
    if (groupPossition < this->getNVolumes())
    {
        return groupPossition;
    }

    if (!onlyElements)
    {
        groupPossition -= this->getNVolumes();
        if (groupPossition < this->getNVectorFields())
        {
            return groupPossition;
        }

        groupPossition -= this->getNVectorFields();
        if (groupPossition < this->getNScalarFields())
        {
            return groupPossition;
        }

        groupPossition -= this->getNScalarFields();
        if (groupPossition < this->getNStreamLines())
        {
            return groupPossition;
        }

        groupPossition -= this->getNStreamLines();
        if (groupPossition < this->getNCuts())
        {
            return groupPossition;
        }

        groupPossition -= this->getNCuts();
        if (groupPossition < this->getNIsos())
        {
            return groupPossition;
        }
    }

    return RConstants::eod;
} /* RModel::getEntityGroupPosition */


uint RModel::getElementGroupID(REntityGroupType entityType, uint entityID) const
{
    return this->getEntityGroupID(entityType,entityID,true);
} /* RModel::getElementGroupID */


uint RModel::getEntityGroupID(REntityGroupType entityType, uint entityID, bool onlyElements) const
{
    uint elementGroupID = 0;
    switch (entityType)
    {
        case R_ENTITY_GROUP_POINT:
            if (entityID > this->getNPoints())
            {
                return RConstants::eod;
            }
            break;
        case R_ENTITY_GROUP_LINE:
            if (entityID > this->getNLines())
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            break;
        case R_ENTITY_GROUP_SURFACE:
            if (entityID > this->getNSurfaces())
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            break;
        case R_ENTITY_GROUP_VOLUME:
            if (entityID > this->getNVolumes())
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            elementGroupID += this->getNSurfaces();
            break;
        case R_ENTITY_GROUP_VECTOR_FIELD:
            if (entityID > this->getNVectorFields() || onlyElements)
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            elementGroupID += this->getNSurfaces();
            elementGroupID += this->getNVolumes();
            break;
        case R_ENTITY_GROUP_SCALAR_FIELD:
            if (entityID > this->getNScalarFields() || onlyElements)
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            elementGroupID += this->getNSurfaces();
            elementGroupID += this->getNVolumes();
            elementGroupID += this->getNVectorFields();
            break;
        case R_ENTITY_GROUP_STREAM_LINE:
            if (entityID > this->getNStreamLines() || onlyElements)
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            elementGroupID += this->getNSurfaces();
            elementGroupID += this->getNVolumes();
            elementGroupID += this->getNVectorFields();
            elementGroupID += this->getNScalarFields();
            break;
        case R_ENTITY_GROUP_CUT:
            if (entityID > this->getNCuts() || onlyElements)
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            elementGroupID += this->getNSurfaces();
            elementGroupID += this->getNVolumes();
            elementGroupID += this->getNVectorFields();
            elementGroupID += this->getNScalarFields();
            elementGroupID += this->getNStreamLines();
            break;
        case R_ENTITY_GROUP_ISO:
            if (entityID > this->getNIsos() || onlyElements)
            {
                return RConstants::eod;
            }
            elementGroupID += this->getNPoints();
            elementGroupID += this->getNLines();
            elementGroupID += this->getNSurfaces();
            elementGroupID += this->getNVolumes();
            elementGroupID += this->getNVectorFields();
            elementGroupID += this->getNScalarFields();
            elementGroupID += this->getNStreamLines();
            elementGroupID += this->getNCuts();
            break;
        default:
            return RConstants::eod;
    }

    elementGroupID += entityID;

    return elementGroupID;
} /* RModel::getEntityGroupID */


std::vector<uint> RModel::getEntityGroupIDs(REntityGroupType entityType) const
{
    uint nEntities = 0;

    switch (entityType)
    {
        case R_ENTITY_GROUP_POINT:
            nEntities = this->getNPoints();
            break;
        case R_ENTITY_GROUP_LINE:
            nEntities = this->getNLines();
            break;
        case R_ENTITY_GROUP_SURFACE:
            nEntities = this->getNSurfaces();
            break;
        case R_ENTITY_GROUP_VOLUME:
            nEntities = this->getNVolumes();
            break;
        case R_ENTITY_GROUP_VECTOR_FIELD:
            nEntities = this->getNVectorFields();
            break;
        case R_ENTITY_GROUP_SCALAR_FIELD:
            nEntities = this->getNScalarFields();
            break;
        case R_ENTITY_GROUP_STREAM_LINE:
            nEntities = this->getNStreamLines();
            break;
        case R_ENTITY_GROUP_CUT:
            nEntities = this->getNCuts();
            break;
        case R_ENTITY_GROUP_ISO:
            nEntities = this->getNIsos();
            break;
        default:
            nEntities = 0;
            break;
    }

    std::vector<uint> groupIDs;

    for (uint i=0;i<nEntities;i++)
    {
        groupIDs.push_back(this->getEntityGroupID(entityType,i));
    }

    return groupIDs;
} /* RModel::getEntityGroupIDs */


QMap<REntityGroupType,RUVector> RModel::getEntityIDMap() const
{
    QMap<REntityGroupType,RUVector> entityIDMap;

    RUVector envIDs;

    uint grpID = 0;

    // Points
    envIDs.resize(this->getNPoints());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_POINT] = envIDs;

    // Lines
    envIDs.resize(this->getNLines());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_LINE] = envIDs;

    // Surfaces
    envIDs.resize(this->getNSurfaces());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_SURFACE] = envIDs;

    // Volumes
    envIDs.resize(this->getNVolumes());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_VOLUME] = envIDs;

    // Vector fields
    envIDs.resize(this->getNVectorFields());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_VECTOR_FIELD] = envIDs;

    // Scalar fields
    envIDs.resize(this->getNScalarFields());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_SCALAR_FIELD] = envIDs;

    // Stream lines
    envIDs.resize(this->getNStreamLines());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_STREAM_LINE] = envIDs;

    // Cuts
    envIDs.resize(this->getNCuts());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_CUT] = envIDs;

    // ISOs
    envIDs.resize(this->getNIsos());
    for (uint i=0;i<envIDs.size();i++)
    {
        envIDs[i] = grpID++;
    }
    entityIDMap[R_ENTITY_GROUP_ISO] = envIDs;

    return entityIDMap;
} /* RModel::getEntityIDMap */


bool RModel::getEntityID(uint groupID, REntityGroupType &entityType, uint &entityID) const
{
    uint ceid = 0;
    uint cgid = this->getNPoints();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_POINT;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNLines();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_LINE;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNSurfaces();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_SURFACE;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNVolumes();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_VOLUME;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNVectorFields();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_VECTOR_FIELD;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNScalarFields();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_SCALAR_FIELD;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNStreamLines();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_STREAM_LINE;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNCuts();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_CUT;
        entityID = groupID - ceid;
        return true;
    }
    ceid = cgid;
    cgid += this->getNIsos();
    if (groupID < cgid)
    {
        entityType = R_ENTITY_GROUP_ISO;
        entityID = groupID - ceid;
        return true;
    }
    return false;
} /* RModel::getEntityID */


uint RModel::findElementID(REntityGroupType entityType, uint entityID, uint elementPosition) const
{
    uint groupID = this->getElementGroupID(entityType,entityID);
    if (groupID == RConstants::eod)
    {
        return RConstants::eod;
    }
    const RElementGroup *pElementGroup = this->getElementGroupPtr(groupID);
    if (!pElementGroup)
    {
        return RConstants::eod;
    }
    return pElementGroup->get(elementPosition);
} /* RModel::findElementID */


uint RModel::findNodeID(REntityGroupType entityType, uint entityID, uint elementPosition, uint nodePosition) const
{
    uint elementID = this->findElementID(entityType,entityID,elementPosition);
    if (elementID == RConstants::eod)
    {
        return RConstants::eod;
    }
    const RElement &rElement = this->getElement(elementID);
    if (nodePosition >= rElement.size())
    {
        return RConstants::eod;
    }
    return rElement.getNodeId(nodePosition);
} /* RModel::findNodeID */


std::vector<uint> RModel::findElementIDs(REntityGroupType entityType, const std::vector<uint> entityIDs) const
{
    std::vector<uint> elementIDsSet;
    elementIDsSet.resize(this->getNElements(),RConstants::eod);
    uint nElementIDs = 0;

    for (uint i=0;i<entityIDs.size();i++)
    {
        uint groupID = this->getElementGroupID(entityType,entityIDs[i]);
        if (groupID == RConstants::eod)
        {
            throw RError(RError::Type::Application,R_ERROR_REF,"Invalid entity ID.");
        }
        const RElementGroup *pElementGroup = this->getElementGroupPtr(groupID);
        if (!pElementGroup)
        {
            throw RError(RError::Type::Application,R_ERROR_REF,"Invalid entity ID. Element group was not found.");
        }
        for (uint j=0;j<pElementGroup->size();j++)
        {
            if (elementIDsSet[pElementGroup->get(j)] == RConstants::eod)
            {
                elementIDsSet[pElementGroup->get(j)] = nElementIDs++;
            }
        }
    }

    std::vector<uint> elementIDs(nElementIDs);
    for (uint i=0;i<elementIDsSet.size();i++)
    {
        if (elementIDsSet[i] != RConstants::eod)
        {
            elementIDs[elementIDsSet[i]] = i;
        }
    }

    return elementIDs;
} /* RModel::findElementIDs */


void RModel::mergeEntities(REntityGroupType entityType, const QList<uint> &entityIDs)
{
    if (entityIDs.size() < 2)
    {
        return;
    }

    switch (entityType)
    {
        case R_ENTITY_GROUP_POINT:
        {
            RLogger::info("Merging point entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>0;i--)
            {
                for (uint j=0;j<this->getPoint(entityIDs[i]).size();j++)
                {
                    this->getPoint(entityIDs[0]).add(this->getPoint(entityIDs[i]).get(j));
                }
                this->removePoint(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_LINE:
        {
            RLogger::info("Merging line entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>0;i--)
            {
                for (uint j=0;j<this->getLine(entityIDs[i]).size();j++)
                {
                    this->getLine(entityIDs[0]).add(this->getLine(entityIDs[i]).get(j));
                }
                this->removeLine(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_SURFACE:
        {
            RLogger::info("Merging surface entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>0;i--)
            {
                for (uint j=0;j<this->getSurface(entityIDs[i]).size();j++)
                {
                    this->getSurface(entityIDs[0]).add(this->getSurface(entityIDs[i]).get(j));
                }
                this->removeSurface(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_VOLUME:
        {
            RLogger::info("Merging volume entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>0;i--)
            {
                for (uint j=0;j<this->getVolume(entityIDs[i]).size();j++)
                {
                    this->getVolume(entityIDs[0]).add(this->getVolume(entityIDs[i]).get(j));
                }
                this->removeVolume(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        default:
        {
            break;
        }
    }
} /* RModel::mergeEntities */


void RModel::removeEntities(REntityGroupType entityType, const QList<uint> &entityIDs)
{
    if (entityIDs.size() == 0)
    {
        return;
    }

    switch (entityType)
    {
        case R_ENTITY_GROUP_POINT:
        {
            RLogger::info("Removing point entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing point \'%s\'\n",this->getPoint(entityIDs[i]).getName().toUtf8().constData());
                this->removePoint(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_LINE:
        {
            RLogger::info("Removing line entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing line \'%s\'\n",this->getLine(entityIDs[i]).getName().toUtf8().constData());
                this->removeLine(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_SURFACE:
        {
            RLogger::info("Removing surface entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing surface \'%s\'\n",this->getSurface(entityIDs[i]).getName().toUtf8().constData());
                this->removeSurface(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_VOLUME:
        {
            RLogger::info("Removing volume entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing volume \'%s\'\n",this->getVolume(entityIDs[i]).getName().toUtf8().constData());
                this->removeVolume(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_VECTOR_FIELD:
        {
            RLogger::info("Removing vector field entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing vector field \'%s\'\n",this->getVectorField(entityIDs[i]).getName().toUtf8().constData());
                this->removeVectorField(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_SCALAR_FIELD:
        {
            RLogger::info("Removing scalar field entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing scalar field \'%s\'\n",this->getScalarField(entityIDs[i]).getName().toUtf8().constData());
                this->removeScalarField(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_STREAM_LINE:
        {
            RLogger::info("Removing stream line entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing stream line \'%s\'\n",this->getStreamLine(entityIDs[i]).getName().toUtf8().constData());
                this->removeStreamLine(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_CUT:
        {
            RLogger::info("Removing cut entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing cut \'%s\'\n",this->getCut(entityIDs[i]).getName().toUtf8().constData());
                this->removeCut(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        case R_ENTITY_GROUP_ISO:
        {
            RLogger::info("Removing iso entities\n");
            RLogger::indent();
            for (int i=entityIDs.size()-1;i>=0;i--)
            {
                RLogger::info("Removing iso \'%s\'\n",this->getIso(entityIDs[i]).getName().toUtf8().constData());
                this->removeIso(entityIDs[i]);
            }
            RLogger::unindent();
            break;
        }
        default:
        {
            break;
        }
    }
} /* RModel::removeEntities */


/*********************************************************************
 * Point interface                                                   *
 *********************************************************************/


uint RModel::getNPoints() const
{
    return uint(this->points.size());
} /* RModel::getNPoints */


void RModel::setNPoints (uint npoints)
{
    uint oldSize=uint(this->points.size());
    this->points.resize(npoints);
    for (uint i=oldSize;i<npoints;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_POINT,oldSize));
    }
    for (uint i=npoints;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_POINT,npoints));
    }
} /* RModel::setNPoints */


const RPoint * RModel::getPointPtr (uint position) const
{
    R_ERROR_ASSERT (position < this->points.size());
    return &this->points[position];
} /* RModel::getPointPtr */


RPoint * RModel::getPointPtr (uint position)
{
    R_ERROR_ASSERT (position < this->points.size());
    return &this->points[position];
} /* RModel::getPointPtr */


const RPoint &RModel::getPoint (uint position) const
{
    R_ERROR_ASSERT (position < this->points.size());
    return this->points[position];
} /* RModel::getPoint */


RPoint &RModel::getPoint (uint position)
{
    R_ERROR_ASSERT (position < this->points.size());
    return this->points[position];
} /* RModel::getPoint */


void RModel::addPoint (const RPoint &point)
{
    this->points.push_back (point);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_POINT,uint(this->points.size()-1)));
} /* RModel::addPoint */


void RModel::setPoint (uint  position,
                        const RPoint &point)
{
    R_ERROR_ASSERT (position < this->points.size());
    this->points[position] = point;
} /* RModel::setPoint */


void RModel::removePoint (uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_POINT,position));

    std::vector<RPoint>::iterator iter;

    R_ERROR_ASSERT (position < this->points.size());

    iter = this->points.begin();
    std::advance (iter, position);

    this->points.erase (iter);
} /* RModel::removePoint */


/*********************************************************************
 * Line interface                                                    *
 *********************************************************************/


uint RModel::getNLines() const
{
    return uint(this->lines.size());
} /* RModel::getNLines */


void RModel::setNLines (uint nlines)
{
    uint oldSize=uint(this->lines.size());
    this->lines.resize(nlines);
    for (uint i=oldSize;i<nlines;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_LINE,oldSize));
    }
    for (uint i=nlines;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_LINE,nlines));
    }
} /* RModel::setNLines */


const RLine * RModel::getLinePtr (uint position) const
{
    R_ERROR_ASSERT (position < this->lines.size());
    return &this->lines[position];
} /* RModel::getLinePtr */


RLine * RModel::getLinePtr (uint position)
{
    R_ERROR_ASSERT (position < this->lines.size());
    return &this->lines[position];
} /* RModel::getLinePtr */


const RLine &RModel::getLine (uint position) const
{
    R_ERROR_ASSERT (position < this->lines.size());
    return this->lines[position];
} /* RModel::getLine */


RLine &RModel::getLine (uint position)
{
    R_ERROR_ASSERT (position < this->lines.size());
    return this->lines[position];
} /* RModel::getLine */


void RModel::addLine (const RLine &line)
{
    this->lines.push_back (line);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_LINE,uint(this->lines.size()-1)));
} /* RModel::addLine */


void RModel::setLine (uint  position,
                       const RLine  &line)
{
    R_ERROR_ASSERT (position < this->lines.size());
    this->lines[position] = line;
} /* RModel::setLine */


void RModel::removeLine (uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_LINE,position));

    std::vector<RLine>::iterator iter;

    R_ERROR_ASSERT (position < this->lines.size());

    iter = this->lines.begin();
    std::advance (iter, position);

    this->lines.erase (iter);
} /* RModel::removeLine */


/*********************************************************************
 * Surface interface                                                    *
 *********************************************************************/


uint RModel::getNSurfaces() const
{
    return uint(this->surfaces.size());
} /* RModel::getNSurfaces */


void RModel::setNSurfaces (uint nsurfaces)
{
    uint oldSize=uint(this->surfaces.size());
    this->surfaces.resize(nsurfaces);
    for (uint i=oldSize;i<nsurfaces;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SURFACE,oldSize));
    }
    for (uint i=nsurfaces;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SURFACE,nsurfaces));
    }
} /* RModel::setNSurfaces */


const RSurface * RModel::getSurfacePtr (uint position) const
{
    R_ERROR_ASSERT (position < this->surfaces.size());
    return &this->surfaces[position];
} /* RModel::getSurfacePtr */


RSurface * RModel::getSurfacePtr (uint position)
{
    R_ERROR_ASSERT (position < this->surfaces.size());
    return &this->surfaces[position];
} /* RModel::getSurfacePtr */


const RSurface &RModel::getSurface (uint position) const
{
    R_ERROR_ASSERT (position < this->surfaces.size());
    return this->surfaces[position];
} /* RModel::getSurface */


RSurface &RModel::getSurface (uint position)
{
    R_ERROR_ASSERT (position < this->surfaces.size());
    return this->surfaces[position];
} /* RModel::getSurface */


void RModel::addSurface (const RSurface &surface)
{
    this->surfaces.push_back (surface);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SURFACE,uint(this->surfaces.size()-1)));
} /* RModel::add_surface */


void RModel::setSurface (uint    position,
                          const RSurface &surface)
{
    R_ERROR_ASSERT (position < this->surfaces.size());
    this->surfaces[position] = surface;
} /* RModel::addSurface */


void RModel::removeSurface (uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SURFACE,position));

    std::vector<RSurface>::iterator iter;

    R_ERROR_ASSERT (position < this->surfaces.size());

    iter = this->surfaces.begin();
    std::advance (iter, position);

    this->surfaces.erase (iter);
} /* RModel::removeSurface */


bool RModel::checkIfSurfaceIsClosed(uint surfaceID) const
{
    QList<uint> surfaceIDList;
    surfaceIDList.append(surfaceID);
    return this->checkIfSurfacesAreClosed(surfaceIDList);
} /* RModel::checkIfSurfaceIsClosed */


bool RModel::checkIfSurfacesAreClosed(const QList<uint> &surfaceIDs) const
{
    // Build book of elements, which are part of the surface.
    std::vector<bool> elementBook;
    elementBook.resize(this->getNElements(),false);

    for (int i=0;i<surfaceIDs.size();i++)
    {
        const RSurface &rSurface = this->getSurface(surfaceIDs[i]);
        for (uint j=0;j<rSurface.size();j++)
        {
            elementBook[rSurface.get(j)] = true;
        }
    }

    for (uint i=0;i<elementBook.size();i++)
    {
        if (elementBook[i])
        {
            const std::vector<uint> *neighborIDs = this->getNeighborIDs(i);
            if (!neighborIDs)
            {
                return false;
            }
            if (neighborIDs->size() < RElement::getNNeighbors(this->getElement(i).getType()))
            {
                return false;
            }
            for (uint j=0;j<neighborIDs->size();j++)
            {
                if (!elementBook[neighborIDs->at(j)])
                {
                    return false;
                }
            }
        }
    }

    return true;
} /* RModel::checkIfSurfacesAreClosed */


//! Check if two segments are collinear and overlap along a non-zero length.
static bool segmentsOverlap(const RR3Vector &a1, const RR3Vector &a2, const RR3Vector &b1, const RR3Vector &b2)
{
    RR3Vector d;
    RR3Vector::subtract(a2,a1,d);
    double length = d.normalize();
    if (length < RConstants::eps)
    {
        return false;
    }
    double tolerance = 1.0e-4 * length;

    double t[2];
    const RR3Vector *b[2] = {&b1,&b2};
    for (uint i=0;i<2;i++)
    {
        RR3Vector v;
        RR3Vector::subtract(*b[i],a1,v);
        RR3Vector c;
        RR3Vector::cross(v,d,c);
        if (c.length() > tolerance)
        {
            return false;
        }
        t[i] = RR3Vector::dot(v,d);
    }

    double overlap = std::min(length,std::max(t[0],t[1])) - std::max(0.0,std::min(t[0],t[1]));
    return (overlap > tolerance);
}

//! Triangle used for ray casting.
struct RayTriangle
{
    RR3Vector v[3];
    uint elementID;
};

//! Return number of corner nodes of surface element (0 if element is not a surface element).
static uint findSurfaceElementCorners(const RElement &rElement)
{
    switch (rElement.getType())
    {
        case R_ELEMENT_TRI1:
        case R_ELEMENT_TRI2:
            return 3;
        case R_ELEMENT_QUAD1:
        case R_ELEMENT_QUAD2:
            return 4;
        default:
            return 0;
    }
}

//! Count number of triangles hit by a ray (Moller-Trumbore).
//! Triangles belonging to excluded element are skipped.
//! If stopAtFirst is true counting stops at first hit.
static uint countRayHits(const RR3Vector &origin, const RR3Vector &direction, const std::vector<RayTriangle> &triangles, uint excludeElementID, bool stopAtFirst)
{
    uint nHits = 0;
    for (const RayTriangle &triangle : triangles)
    {
        if (triangle.elementID == excludeElementID)
        {
            continue;
        }
        RR3Vector e1, e2, p, s, q;
        RR3Vector::subtract(triangle.v[1],triangle.v[0],e1);
        RR3Vector::subtract(triangle.v[2],triangle.v[0],e2);
        RR3Vector::cross(direction,e2,p);
        double det = RR3Vector::dot(e1,p);
        if (std::fabs(det) < RConstants::eps * e1.length() * e2.length())
        {
            continue;
        }
        double invDet = 1.0 / det;
        RR3Vector::subtract(origin,triangle.v[0],s);
        double u = RR3Vector::dot(s,p) * invDet;
        if (u < 0.0 || u > 1.0)
        {
            continue;
        }
        RR3Vector::cross(s,e1,q);
        double v = RR3Vector::dot(direction,q) * invDet;
        if (v < 0.0 || u + v > 1.0)
        {
            continue;
        }
        if (RR3Vector::dot(e2,q) * invDet > 0.0)
        {
            nHits++;
            if (stopAtFirst)
            {
                break;
            }
        }
    }
    return nHits;
}

//! Determine orientation of a consistently oriented set of surface elements by casting rays from both sides of its elements.
//! Side from which rays escape to infinity is outside. If no ray escapes, parity of the number of crossed elements is used.
//! Returns 1 if normals point outwards, -1 if inwards and 0 if orientation could not be determined.
static int findSurfaceOrientation(const std::vector<uint> &localIDs,
                                  const RSurface &rSurface,
                                  const std::vector<RNode> &nodes,
                                  const std::vector<RElement> &elements,
                                  const std::vector<RR3Vector> &normals,
                                  const std::vector<bool> &hasNormal,
                                  const std::vector<RayTriangle> &triangles)
{
    const uint maxSamples = 16;

    // Sample largest elements.
    std::vector<std::pair<double,uint>> candidates;
    for (uint localID : localIDs)
    {
        if (!hasNormal[localID])
        {
            continue;
        }
        const RElement &rElement = elements[rSurface.get(localID)];
        double area = 0.0;
        uint nCorners = findSurfaceElementCorners(rElement);
        for (uint k=1;k+1<nCorners;k++)
        {
            area += RTriangle::computeNormal(nodes[rElement.getNodeId(0)],nodes[rElement.getNodeId(k)],nodes[rElement.getNodeId(k+1)],false).length() / 2.0;
        }
        candidates.push_back(std::make_pair(area,localID));
    }
    std::sort(candidates.begin(),candidates.end(),[](const std::pair<double,uint> &a, const std::pair<double,uint> &b) { return a.first > b.first; });
    if (candidates.size() > maxSamples)
    {
        candidates.resize(maxSamples);
    }

    double escapeVotes = 0.0;
    double parityVotes = 0.0;

    for (const std::pair<double,uint> &candidate : candidates)
    {
        uint localID = candidate.second;
        uint elementID = rSurface.get(localID);
        const RElement &rElement = elements[elementID];
        const RR3Vector &normal = normals[localID];

        // Element center and size.
        uint nCorners = findSurfaceElementCorners(rElement);
        RR3Vector center(0.0,0.0,0.0);
        for (uint k=0;k<nCorners;k++)
        {
            const RNode &rNode = nodes[rElement.getNodeId(k)];
            center[0] += rNode.getX() / double(nCorners);
            center[1] += rNode.getY() / double(nCorners);
            center[2] += rNode.getZ() / double(nCorners);
        }
        double offset = 1.0e-6 * std::sqrt(candidate.first);

        RR3Vector u = normal.findOrthogonal();
        u.normalize();
        RR3Vector v;
        RR3Vector::cross(normal,u,v);
        v.normalize();

        bool escapes[2] = {false,false};
        uint nParityHits[2] = {0,0};
        for (uint side=0;side<2;side++)
        {
            double sign = (side == 0) ? 1.0 : -1.0;
            RR3Vector origin(center[0] + sign * offset * normal[0],
                             center[1] + sign * offset * normal[1],
                             center[2] + sign * offset * normal[2]);

            // Directions in the hemisphere of the given side.
            const double tilts[5][2] = {{0.0,0.0},{0.5,0.0},{-0.5,0.0},{0.0,0.5},{0.0,-0.5}};
            for (uint k=0;k<5 && !escapes[side];k++)
            {
                RR3Vector direction(sign * normal[0] + tilts[k][0] * u[0] + tilts[k][1] * v[0],
                                    sign * normal[1] + tilts[k][0] * u[1] + tilts[k][1] * v[1],
                                    sign * normal[2] + tilts[k][0] * u[2] + tilts[k][1] * v[2]);
                direction.normalize();
                escapes[side] = (countRayHits(origin,direction,triangles,elementID,true) == 0);
            }

            // Slightly skewed direction lowers the chance of hitting element edges.
            RR3Vector direction(sign * normal[0] + 0.1234 * u[0] + 0.0567 * v[0],
                                sign * normal[1] + 0.1234 * u[1] + 0.0567 * v[1],
                                sign * normal[2] + 0.1234 * u[2] + 0.0567 * v[2]);
            direction.normalize();
            nParityHits[side] = countRayHits(origin,direction,triangles,elementID,false);
        }

        if (escapes[0] != escapes[1])
        {
            escapeVotes += escapes[0] ? candidate.first : -candidate.first;
        }
        bool outside[2] = {nParityHits[0] % 2 == 0, nParityHits[1] % 2 == 0};
        if (outside[0] != outside[1])
        {
            parityVotes += outside[0] ? candidate.first : -candidate.first;
        }
    }

    if (escapeVotes != 0.0)
    {
        return (escapeVotes > 0.0) ? 1 : -1;
    }
    if (parityVotes != 0.0)
    {
        return (parityVotes > 0.0) ? 1 : -1;
    }
    return 0;
}

void RModel::syncSurfaceNormals()
{
    if (this->getNElements() != this->surfaceNeigs.size())
    {
        this->setSurfaceNeighbors(this->findSurfaceNeighbors());
    }

    // Maximum value of (1 - |cos(angle)|) between normals of coplanar elements.
    const double coplanarTolerance = 1.0e-4;

    auto edgeKey = [](uint n1, uint n2) -> std::pair<uint,uint>
    {
        return (n1 < n2) ? std::make_pair(n1,n2) : std::make_pair(n2,n1);
    };

    std::vector<uint> localIDs(this->getNElements(),RConstants::eod);

    // Triangles of all surface elements used for ray casting.
    std::vector<RayTriangle> rayTriangles;
    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        uint nCorners = findSurfaceElementCorners(rElement);
        for (uint k=1;k+1<nCorners;k++)
        {
            rayTriangles.push_back({{this->nodes[rElement.getNodeId(0)].toVector(),
                                     this->nodes[rElement.getNodeId(k)].toVector(),
                                     this->nodes[rElement.getNodeId(k+1)].toVector()},i});
        }
    }

    uint nSwapped = 0;
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        const RSurface &rSurface = this->getSurface(i);
        uint nSurfaceElements = rSurface.size();

        for (uint j=0;j<nSurfaceElements;j++)
        {
            localIDs[rSurface.get(j)] = j;
        }

        // Element normals, edges and node to element map.
        std::vector<RR3Vector> normals(nSurfaceElements);
        std::vector<bool> hasNormal(nSurfaceElements,false);
        std::vector<std::vector<RElement>> edges(nSurfaceElements);
        std::map<std::pair<uint,uint>,uint> edgeBook;
        std::map<uint,std::vector<uint>> nodeBook;
        std::vector<bool> swapped(nSurfaceElements,false);

        for (uint j=0;j<nSurfaceElements;j++)
        {
            const RElement &rElement = this->getElement(rSurface.get(j));
            double nx, ny, nz;
            if (rElement.findNormal(this->nodes,nx,ny,nz))
            {
                normals[j] = RR3Vector(nx,ny,nz);
                hasNormal[j] = (normals[j].length() > 0.5);
            }
            edges[j] = rElement.generateEdgeElements();
            for (const RElement &rEdge : edges[j])
            {
                edgeBook[edgeKey(rEdge.getNodeId(0),rEdge.getNodeId(1))]++;
            }
            for (uint k=0;k<rElement.size();k++)
            {
                nodeBook[rElement.getNodeId(k)].push_back(j);
            }
        }

        auto swapElement = [&](uint localID)
        {
            this->getElement(rSurface.get(localID)).swapNormal();
            normals[localID] = normals[localID].getOpposite();
            swapped[localID] = !swapped[localID];
        };

        // Coplanar elements touch if they share a manifold edge or if their edges overlap (T-junction).
        auto coplanarElementsTouch = [&](uint localID1, uint localID2) -> bool
        {
            for (const RElement &rEdge1 : edges[localID1])
            {
                for (const RElement &rEdge2 : edges[localID2])
                {
                    std::pair<uint,uint> key1 = edgeKey(rEdge1.getNodeId(0),rEdge1.getNodeId(1));
                    std::pair<uint,uint> key2 = edgeKey(rEdge2.getNodeId(0),rEdge2.getNodeId(1));
                    if (key1 == key2)
                    {
                        if (edgeBook[key1] == 2)
                        {
                            return true;
                        }
                        continue;
                    }
                    if (segmentsOverlap(this->nodes[key1.first].toVector(),this->nodes[key1.second].toVector(),
                                        this->nodes[key2.first].toVector(),this->nodes[key2.second].toVector()))
                    {
                        return true;
                    }
                }
            }
            return false;
        };

        // Group touching coplanar elements into patches and give them the same normal orientation.
        std::vector<uint> patchIDs(nSurfaceElements,RConstants::eod);
        std::vector<std::vector<uint>> patches;

        for (uint j=0;j<nSurfaceElements;j++)
        {
            if (patchIDs[j] != RConstants::eod)
            {
                continue;
            }
            uint patchID = uint(patches.size());
            patches.push_back(std::vector<uint>());
            patchIDs[j] = patchID;
            patches[patchID].push_back(j);

            std::stack<uint> elementStack;
            elementStack.push(j);

            while (!elementStack.empty())
            {
                uint localID = elementStack.top();
                elementStack.pop();
                if (!hasNormal[localID])
                {
                    continue;
                }
                const RElement &rElement = this->getElement(rSurface.get(localID));
                for (uint k=0;k<rElement.size();k++)
                {
                    for (uint candidateID : nodeBook[rElement.getNodeId(k)])
                    {
                        if (patchIDs[candidateID] != RConstants::eod || !hasNormal[candidateID])
                        {
                            continue;
                        }
                        double cosAngle = RR3Vector::dot(normals[localID],normals[candidateID]);
                        if (1.0 - std::fabs(cosAngle) > coplanarTolerance)
                        {
                            continue;
                        }
                        if (!coplanarElementsTouch(localID,candidateID))
                        {
                            continue;
                        }
                        if (cosAngle < 0.0)
                        {
                            swapElement(candidateID);
                        }
                        patchIDs[candidateID] = patchID;
                        patches[patchID].push_back(candidateID);
                        elementStack.push(candidateID);
                    }
                }
            }
        }

        // Links between neighboring elements from different patches.
        // Links over non-manifold edges (shared by more than two elements, e.g. internal faces of multi-body models)
        // do not determine orientation reliably.
        struct PatchLink
        {
            uint localID;
            uint neighborLocalID;
            bool isManifold;
        };
        std::vector<std::vector<PatchLink>> patchLinks(patches.size());
        for (uint j=0;j<nSurfaceElements;j++)
        {
            uint elementID = rSurface.get(j);
            for (uint neighborID : this->surfaceNeigs[elementID])
            {
                uint neighborLocalID = localIDs[neighborID];
                if (neighborLocalID == RConstants::eod || patchIDs[neighborLocalID] == patchIDs[j])
                {
                    continue;
                }
                const RElement &rNeighbor = this->getElement(neighborID);
                bool isManifold = true;
                for (const RElement &rEdge : edges[j])
                {
                    if (rNeighbor.hasNodeId(rEdge.getNodeId(0)) && rNeighbor.hasNodeId(rEdge.getNodeId(1)))
                    {
                        isManifold = (edgeBook[edgeKey(rEdge.getNodeId(0),rEdge.getNodeId(1))] == 2);
                        break;
                    }
                }
                patchLinks[patchIDs[j]].push_back({j,neighborLocalID,isManifold});
            }
        }

        auto swapPatch = [&](uint patchID)
        {
            for (uint localID : patches[patchID])
            {
                swapElement(localID);
            }
        };

        auto isLinkSync = [&](const PatchLink &link) -> bool
        {
            return this->getElement(rSurface.get(link.localID)).isNeighborNormalSync(this->getElement(rSurface.get(link.neighborLocalID)));
        };

        // Synchronize patches connected over manifold edges into components.
        std::vector<uint> componentIDs(patches.size(),RConstants::eod);
        std::vector<std::vector<uint>> components;

        for (uint j=0;j<patches.size();j++)
        {
            if (componentIDs[j] != RConstants::eod)
            {
                continue;
            }
            uint componentID = uint(components.size());
            components.push_back(std::vector<uint>());
            componentIDs[j] = componentID;
            components[componentID].push_back(j);

            std::stack<uint> patchStack;
            patchStack.push(j);

            while (!patchStack.empty())
            {
                uint patchID = patchStack.top();
                patchStack.pop();
                for (const PatchLink &link : patchLinks[patchID])
                {
                    uint neighborPatchID = patchIDs[link.neighborLocalID];
                    if (!link.isManifold || componentIDs[neighborPatchID] != RConstants::eod)
                    {
                        continue;
                    }
                    if (!isLinkSync(link))
                    {
                        swapPatch(neighborPatchID);
                    }
                    componentIDs[neighborPatchID] = componentID;
                    components[componentID].push_back(neighborPatchID);
                    patchStack.push(neighborPatchID);
                }
            }
        }

        // Orient components so that normals point outwards.
        std::vector<bool> componentOriented(components.size(),false);

        for (uint j=0;j<components.size();j++)
        {
            std::vector<uint> componentElements;
            for (uint patchID : components[j])
            {
                componentElements.insert(componentElements.end(),patches[patchID].begin(),patches[patchID].end());
            }

            int orientation = findSurfaceOrientation(componentElements,rSurface,this->nodes,this->elements,normals,hasNormal,rayTriangles);
            if (orientation == 0)
            {
                continue;
            }
            if (orientation < 0)
            {
                for (uint patchID : components[j])
                {
                    swapPatch(patchID);
                }
            }
            componentOriented[j] = true;
        }

        // Components which could not be oriented take orientation from neighbors over non-manifold edges.
        // Oriented components are used as seeds first.
        std::vector<bool> componentChecked(components.size(),false);
        std::vector<uint> seedOrder;
        for (uint j=0;j<components.size();j++)
        {
            if (componentOriented[j])
            {
                seedOrder.push_back(j);
            }
        }
        for (uint j=0;j<components.size();j++)
        {
            if (!componentOriented[j])
            {
                seedOrder.push_back(j);
            }
        }

        for (uint seedID : seedOrder)
        {
            if (componentChecked[seedID])
            {
                continue;
            }
            componentChecked[seedID] = true;

            std::stack<uint> componentStack;
            componentStack.push(seedID);

            while (!componentStack.empty())
            {
                uint componentID = componentStack.top();
                componentStack.pop();
                for (uint patchID : components[componentID])
                {
                    for (const PatchLink &link : patchLinks[patchID])
                    {
                        uint neighborComponentID = componentIDs[patchIDs[link.neighborLocalID]];
                        if (componentChecked[neighborComponentID] || componentOriented[neighborComponentID])
                        {
                            continue;
                        }
                        componentChecked[neighborComponentID] = true;
                        if (!isLinkSync(link))
                        {
                            for (uint neighborPatchID : components[neighborComponentID])
                            {
                                swapPatch(neighborPatchID);
                            }
                        }
                        componentStack.push(neighborComponentID);
                    }
                }
            }
        }

        for (uint j=0;j<nSurfaceElements;j++)
        {
            if (swapped[j])
            {
                nSwapped++;
            }
            localIDs[rSurface.get(j)] = RConstants::eod;
        }
    }
    RLogger::info("Number of swapped elements = %u\n",nSwapped);
} /* RModel::syncSurfaceNormals */


/*********************************************************************
 * Volume interface                                                  *
 *********************************************************************/


uint RModel::getNVolumes() const
{
    return uint(this->volumes.size());
} /* RModel::getNVolumes */


void RModel::setNVolumes (uint nvolumes)
{
    uint oldSize=uint(this->volumes.size());
    this->volumes.resize(nvolumes);
    for (uint i=oldSize;i<nvolumes;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VOLUME,oldSize));
    }
    for (uint i=nvolumes;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VOLUME,nvolumes));
    }
} /* RModel::setNVolumes */


const RVolume * RModel::getVolumePtr (uint position) const
{
    R_ERROR_ASSERT (position < this->volumes.size());
    return &this->volumes[position];
} /* RModel::getVolumePtr */


RVolume * RModel::getVolumePtr (uint position)
{
    R_ERROR_ASSERT (position < this->volumes.size());
    return &this->volumes[position];
} /* RModel::getVolumePtr */


const RVolume &RModel::getVolume (uint position) const
{
    R_ERROR_ASSERT (position < this->volumes.size());
    return this->volumes[position];
} /* RModel::getVolume */


RVolume &RModel::getVolume (uint position)
{
    R_ERROR_ASSERT (position < this->volumes.size());
    return this->volumes[position];
} /* RModel::getVolume */


void RModel::addVolume (const RVolume &volume)
{
    this->volumes.push_back (volume);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VOLUME,uint(this->volumes.size()-1)));
} /* RModel::addVolume */


void RModel::setVolume (uint   position,
                         const RVolume &volume)
{
    R_ERROR_ASSERT (position < this->volumes.size());
    this->volumes[position] = volume;
} /* RModel::setVolume */


void RModel::removeVolume (uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VOLUME,position));

    std::vector<RVolume>::iterator iter;

    R_ERROR_ASSERT (position < this->volumes.size());

    iter = this->volumes.begin();
    std::advance (iter, position);

    this->volumes.erase (iter);
} /* RModel::removeVolume */


/*********************************************************************
 * Vector field interface                                            *
 *********************************************************************/


uint RModel::getNVectorFields() const
{
    return uint(this->vectorFields.size());
} /* RModel::getNVectorFields */


void RModel::setNVectorFields(uint nVectorFields)
{
    uint oldSize=uint(this->vectorFields.size());
    this->vectorFields.resize(nVectorFields);
    for (uint i=oldSize;i<nVectorFields;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VECTOR_FIELD,oldSize));
    }
    for (uint i=nVectorFields;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VECTOR_FIELD,nVectorFields));
    }
} /* RModel::setNVectorFields */


const RVectorField *RModel::getVectorFieldPtr(uint position) const
{
    return &this->vectorFields[position];
} /* RModel::getVectorFieldPtr */


RVectorField *RModel::getVectorFieldPtr(uint position)
{
    R_ERROR_ASSERT (position < this->vectorFields.size());

    return &this->vectorFields[position];
} /* RModel::getVectorFieldPtr */


const RVectorField &RModel::getVectorField(uint position) const
{
    R_ERROR_ASSERT (position < this->vectorFields.size());

    return this->vectorFields[position];
} /* RModel::getVectorField */


RVectorField &RModel::getVectorField(uint position)
{
    R_ERROR_ASSERT (position < this->vectorFields.size());

    return this->vectorFields[position];
} /* RModel::getVectorField */


void RModel::addVectorField(const RVectorField &vectorField)
{
    this->vectorFields.push_back(vectorField);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VECTOR_FIELD,uint(this->vectorFields.size()-1)));
} /* RModel::addVectorField */


void RModel::setVectorField(uint position, const RVectorField &vectorField)
{
    R_ERROR_ASSERT (position < this->vectorFields.size());

    this->vectorFields[position] = vectorField;
} /* RModel::setVectorField */


void RModel::removeVectorField(uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_VECTOR_FIELD,position));

    std::vector<RVectorField>::iterator iter;

    R_ERROR_ASSERT (position < this->vectorFields.size());

    iter = this->vectorFields.begin();
    std::advance (iter, position);

    this->vectorFields.erase (iter);
} /* RModel::removeVectorField */


/*********************************************************************
 * Scalar field interface                                          *
 *********************************************************************/


uint RModel::getNScalarFields() const
{
    return uint(this->scalarFields.size());
} /* RModel::getNScalarFields */


void RModel::setNScalarFields(uint nScalarFields)
{
    uint oldSize=uint(this->scalarFields.size());
    this->scalarFields.resize(nScalarFields);
    for (uint i=oldSize;i<nScalarFields;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SCALAR_FIELD,oldSize));
    }
    for (uint i=nScalarFields;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SCALAR_FIELD,nScalarFields));
    }
} /* RModel::setNScalarFields */


const RScalarField *RModel::getScalarFieldPtr(uint position) const
{
    return &this->scalarFields[position];
} /* RModel::getScalarFieldPtr */


RScalarField *RModel::getScalarFieldPtr(uint position)
{
    R_ERROR_ASSERT (position < this->scalarFields.size());

    return &this->scalarFields[position];
} /* RModel::getScalarFieldPtr */


const RScalarField &RModel::getScalarField(uint position) const
{
    R_ERROR_ASSERT (position < this->scalarFields.size());

    return this->scalarFields[position];
} /* RModel::getScalarField */


RScalarField &RModel::getScalarField(uint position)
{
    R_ERROR_ASSERT (position < this->scalarFields.size());

    return this->scalarFields[position];
} /* RModel::getScalarField */


void RModel::addScalarField(const RScalarField &scalarField)
{
    this->scalarFields.push_back(scalarField);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SCALAR_FIELD,uint(this->scalarFields.size()-1)));
} /* RModel::addScalarField */


void RModel::setScalarField(uint position, const RScalarField &scalarField)
{
    R_ERROR_ASSERT (position < this->scalarFields.size());

    this->scalarFields[position] = scalarField;
} /* RModel::setScalarField */


void RModel::removeScalarField(uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_SCALAR_FIELD,position));

    std::vector<RScalarField>::iterator iter;

    R_ERROR_ASSERT (position < this->scalarFields.size());

    iter = this->scalarFields.begin();
    std::advance (iter, position);

    this->scalarFields.erase (iter);
} /* RModel::removeScalarField */


/*********************************************************************
 * Stream line interface                                             *
 *********************************************************************/


uint RModel::getNStreamLines() const
{
    return uint(this->streamLines.size());
} /* RModel::getNStreamLines */


void RModel::setNStreamLines(uint nStreamLines)
{
    uint oldSize=uint(this->streamLines.size());
    this->streamLines.resize(nStreamLines);
    for (uint i=oldSize;i<nStreamLines;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_STREAM_LINE,oldSize));
    }
    for (uint i=nStreamLines;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_STREAM_LINE,nStreamLines));
    }
} /* RModel::setNStreamLines */


const RStreamLine *RModel::getStreamLinePtr(uint position) const
{
    R_ERROR_ASSERT (position < this->streamLines.size());
    return &this->streamLines[position];
} /* RModel::getStreamLinePtr */


RStreamLine *RModel::getStreamLinePtr(uint position)
{
    R_ERROR_ASSERT (position < this->streamLines.size());
    return &this->streamLines[position];
} /* RModel::getStreamLinePtr */


const RStreamLine &RModel::getStreamLine(uint position) const
{
    R_ERROR_ASSERT (position < this->streamLines.size());
    return this->streamLines[position];
} /* RModel::getStreamLine */


RStreamLine &RModel::getStreamLine(uint position)
{
    R_ERROR_ASSERT (position < this->streamLines.size());
    return this->streamLines[position];
} /* RModel::getStreamLine */


void RModel::addStreamLine(const RStreamLine &streamLine)
{
    this->streamLines.push_back(streamLine);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_STREAM_LINE,uint(this->streamLines.size()-1)));
} /* RModel::addStreamLine */


void RModel::setStreamLine(uint position, const RStreamLine &streamLine)
{
    R_ERROR_ASSERT (position < this->streamLines.size());
    this->streamLines[position] = streamLine;
} /* RModel::setStreamLine */


void RModel::removeStreamLine(uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_STREAM_LINE,position));

    std::vector<RStreamLine>::iterator iter;

    R_ERROR_ASSERT (position < this->streamLines.size());

    iter = this->streamLines.begin();
    std::advance (iter, position);

    this->streamLines.erase (iter);
} /* RModel::removeStreamLine */


/*********************************************************************
 * Cut interface                                                     *
 *********************************************************************/


uint RModel::getNCuts() const
{
    return uint(this->cuts.size());
} /* RModel::getNCuts */


void RModel::setNCuts(uint nCuts)
{
    uint oldSize=uint(this->cuts.size());
    this->cuts.resize(nCuts);
    for (uint i=oldSize;i<nCuts;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_CUT,oldSize));
    }
    for (uint i=nCuts;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_CUT,nCuts));
    }
} /* RModel::setNCuts */


const RCut *RModel::getCutPtr(uint position) const
{
    R_ERROR_ASSERT (position < this->cuts.size());
    return &this->cuts[position];
} /* RModel::getCutPtr */


RCut *RModel::getCutPtr(uint position)
{
    R_ERROR_ASSERT (position < this->cuts.size());
    return &this->cuts[position];
} /* RModel::getCutPtr */


const RCut &RModel::getCut(uint position) const
{
    R_ERROR_ASSERT (position < this->cuts.size());
    return this->cuts[position];
} /* RModel::getCut */


RCut &RModel::getCut(uint position)
{
    R_ERROR_ASSERT (position < this->cuts.size());
    return this->cuts[position];
} /* RModel::getCut */


void RModel::addCut(const RCut &cut)
{
    this->cuts.push_back(cut);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_CUT,uint(this->cuts.size()-1)));
} /* RModel::addCut */


void RModel::setCut(uint position, const RCut &cut)
{
    R_ERROR_ASSERT (position < this->cuts.size());

    this->cuts[position] = cut;
} /* RModel::setCut */


void RModel::removeCut(uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_CUT,position));

    std::vector<RCut>::iterator iter;

    R_ERROR_ASSERT (position < this->cuts.size());

    iter = this->cuts.begin();
    std::advance (iter, position);

    this->cuts.erase (iter);
} /* RModel::removeCut */


/*********************************************************************
 * ISO interface                                                     *
 *********************************************************************/


uint RModel::getNIsos() const
{
    return uint(this->isos.size());
} /* RModel::getNIsos */


void RModel::setNIsos(uint nIsos)
{
    uint oldSize=uint(this->isos.size());
    this->isos.resize(nIsos);
    for (uint i=oldSize;i<nIsos;i++)
    {
        this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_ISO,oldSize));
    }
    for (uint i=nIsos;i<oldSize;i++)
    {
        this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_ISO,nIsos));
    }
} /* RModel::setNIsos */


const RIso *RModel::getIsoPtr(uint position) const
{
    R_ERROR_ASSERT (position < this->isos.size());
    return &this->isos[position];
} /* RModel::getIsoPtr */


RIso *RModel::getIsoPtr(uint position)
{
    R_ERROR_ASSERT (position < this->isos.size());
    return &this->isos[position];
} /* RModel::getIsoPtr */


const RIso &RModel::getIso(uint position) const
{
    R_ERROR_ASSERT (position < this->isos.size());
    return this->isos[position];
} /* RModel::getIso */


RIso &RModel::getIso(uint position)
{
    R_ERROR_ASSERT (position < this->isos.size());
    return this->isos[position];
} /* RModel::getIso */


void RModel::addIso(const RIso &iso)
{
    this->isos.push_back(iso);
    this->addEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_ISO,uint(this->isos.size()-1)));
} /* RModel::addIso */


void RModel::setIso(uint position, const RIso &iso)
{
    R_ERROR_ASSERT (position < this->isos.size());
    this->isos[position] = iso;
} /* RModel::setIso */


void RModel::removeIso(uint position)
{
    this->removeEntityGroupIdReference(this->getEntityGroupID(R_ENTITY_GROUP_ISO,position));

    std::vector<RIso>::iterator iter;

    R_ERROR_ASSERT (position < this->isos.size());

    iter = this->isos.begin();
    std::advance (iter, position);

    this->isos.erase (iter);
} /* RModel::removeIso */


uint RModel::findVariablePositionByDisplayType(const REntityGroupData &entityGroupData, REntityGroupVariableDisplayTypeMask displayTypeMask) const
{
    std::vector<RVariableType> variableTypes = entityGroupData.findVariablesByDisplayType(displayTypeMask);

    for (uint i=0;i<variableTypes.size();i++)
    {
        uint variablePosition = this->findVariable(variableTypes[i]);
        if (variablePosition != RConstants::eod)
        {
            return variablePosition;
        }
    }

    return RConstants::eod;
} /* RModel::findVariablePositionByDisplayType */


const RVariable *RModel::findVariableByDisplayType(REntityGroupVariableDisplayTypeMask displayTypeMask, REntityGroupType entityType, uint entityID) const
{
    uint groupID = this->getEntityGroupID(entityType,entityID);
    if (groupID == RConstants::eod)
    {
        return nullptr;
    }

    const REntityGroup *pEntity = this->getEntityGroupPtr(groupID);
    if (!pEntity)
    {
        return nullptr;
    }

    uint variablePosition = this->findVariablePositionByDisplayType(pEntity->getData(),displayTypeMask);
    if (variablePosition == RConstants::eod)
    {
        return nullptr;
    }

    return &this->getVariable(variablePosition);
} /* RModel::findVariableByDisplayType */


std::vector<RRVector> RModel::getElementResultsValues(RVariableType variableType,
                                                      uint elementID) const
{
    uint variablePosition = this->findVariable(variableType);
    if (variablePosition == RConstants::eod)
    {
        return std::vector<RRVector>();
    }

    std::vector<RRVector> variableVectors;

    const RVariable &rVariable = this->getVariable(variablePosition);
    if (rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
    {
        variableVectors.push_back(rVariable.getValueVector(elementID));
    }
    else if (rVariable.getApplyType() == R_VARIABLE_APPLY_NODE)
    {
        const RElement &rElement = this->getElement(elementID);
        for (uint i=0;i<rElement.size();i++)
        {
            variableVectors.push_back(rVariable.getValueVector(rElement.getNodeId(i)));
        }
    }

    return variableVectors;
} /* RModel::getElementResultsValues */


RRVector RModel::getNodeResultsValues(RVariableType variableType,
                                      uint nodeID) const
{
    uint variablePosition = this->findVariable(variableType);
    if (variablePosition == RConstants::eod)
    {
        return RRVector();
    }
    const RVariable &rVariable = this->getVariable(variablePosition);
    if (rVariable.getApplyType() != R_VARIABLE_APPLY_NODE)
    {
        return RRVector();
    }

    return rVariable.getValueVector(nodeID);
} /* RModel::getNodeResultsValues */


std::vector<RRVector> RModel::getInterpolatedElementResultsValues(RVariableType variableType,
                                                                  REntityGroupType entityGroupType,
                                                                  uint entityID,
                                                                  uint elementID) const
{
    uint variablePosition = this->findVariable(variableType);
    if (variablePosition == RConstants::eod)
    {
        return std::vector<RRVector>();
    }

    const RInterpolatedElement *pIElement = nullptr;
    switch (entityGroupType)
    {
        case R_ENTITY_GROUP_CUT:
        {
            pIElement = &this->getCut(entityID).at(elementID);
            break;
        }
        case R_ENTITY_GROUP_ISO:
        {
            pIElement = &this->getIso(entityID).at(elementID);
            break;
        }
        default:
        {
            return std::vector<RRVector>();
        }
    }
    if (!pIElement)
    {
        return std::vector<RRVector>();
    }
    if (pIElement->size() == 0)
    {
        return std::vector<RRVector>();
    }

    std::vector<RRVector> resultsValues;

    const RVariable &rVariable = this->getVariable(variablePosition);

    if (rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
    {
        resultsValues.push_back(rVariable.getValueVector(pIElement->at(0).getElementID()));
    }
    else if (rVariable.getApplyType() == R_VARIABLE_APPLY_NODE)
    {
        for (uint i=0;i<pIElement->size();i++)
        {
            resultsValues.push_back(this->getInterpolatedNodeResultsValues(variableType,entityGroupType,entityID,elementID,i));
        }
    }

    return resultsValues;
} /* RModel::getInterpolatedElementResultsValues */


RRVector RModel::getInterpolatedNodeResultsValues(RVariableType variableType,
                                                  REntityGroupType entityGroupType,
                                                  uint entityID,
                                                  uint elementID,
                                                  uint nodeID) const
{
    uint variablePosition = this->findVariable(variableType);
    if (variablePosition == RConstants::eod)
    {
        return RRVector();
    }

    const RInterpolatedElement *pIElement = nullptr;
    switch (entityGroupType)
    {
        case R_ENTITY_GROUP_CUT:
        {
            pIElement = &this->getCut(entityID).at(elementID);
            break;
        }
        case R_ENTITY_GROUP_ISO:
        {
            pIElement = &this->getIso(entityID).at(elementID);
            break;
        }
        default:
        {
            return RRVector();
        }
    }
    if (!pIElement)
    {
        return RRVector();
    }

    const RInterpolatedNode &rINode = pIElement->at(nodeID);

    const RVariable &rVariable = this->getVariable(variablePosition);

    if (rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
    {
        return rVariable.getValueVector(rINode.getElementID());
    }
    else if (rVariable.getApplyType() == R_VARIABLE_APPLY_NODE)
    {
        const RElement &rElement = this->getElement(rINode.getElementID());

        RRVector nodeValues;
        nodeValues.resize(rElement.size());

        RRVector resultsValues(rVariable.getNVectors());

        for (uint i=0;i<rVariable.getNVectors();i++)
        {
            for (uint j=0;j<rElement.size();j++)
            {
                nodeValues[j] = rVariable.getValue(i,rElement.getNodeId(j));
            }
            resultsValues[i] = rElement.interpolate(this->getNodes(),rINode,nodeValues);
        }
        return resultsValues;
    }

    return RRVector();
} /* RModel::getInterpolatedNodeResultsValues */


RRVector RModel::getInterpolatedResultsValues(RVariableType variableType, const RNode &rNode, REntityGroupTypeMask entityGroup) const
{
    uint variablePosition = this->findVariable(variableType);
    if (variablePosition == RConstants::eod)
    {
        return RRVector();
    }

    RRVector volumes;

    // Find element containing given position.
    uint elementPos = RConstants::eod;
    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        if (RElementGroup::getGroupType(rElement.getType()) &entityGroup)
        {
            if (rElement.isInside(this->getNodes(),rNode,volumes))
            {
                elementPos = i;
                break;
            }
        }
    }
    if (elementPos == RConstants::eod)
    {
        return RRVector();
    }

    const RVariable &rVariable = this->getVariable(variablePosition);

    if (rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
    {
        return rVariable.getValueVector(elementPos);
    }
    else if (rVariable.getApplyType() == R_VARIABLE_APPLY_NODE)
    {
        const RElement &rElement = this->getElement(elementPos);
        RRVector nodeValues(rElement.size());

        RRVector resultsValues(rVariable.getNVectors());

        for (uint i=0;i<rVariable.getNVectors();i++)
        {
            for (uint j=0;j<rElement.size();j++)
            {
                nodeValues[j] = rVariable.getValue(i,rElement.getNodeId(j));
            }
            resultsValues[i] = rElement.interpolate(this->getNodes(),rNode,nodeValues,volumes);
        }
        return resultsValues;
    }

    return RRVector();
} /* RModel::getInterpolatedResultsValues */


/*************************************************************
 * Geometry transformation                                   *
 *************************************************************/


void RModel::rotateGeometry(const QSet<uint> &nodeIDs, const RR3Vector &rotationVector, const RR3Vector &rotationCenter)
{
    RLogger::info("Rotate\n");
    RLogger::info("  Vector: %s\n",rotationVector.toString(true).toUtf8().constData());
    RLogger::info("  Center: %s\n",rotationCenter.toString(true).toUtf8().constData());

    RR3Vector t(-rotationCenter[0],-rotationCenter[1],-rotationCenter[2]);

    double rx = R_DEG_TO_RAD(rotationVector[0]);
    double ry = R_DEG_TO_RAD(rotationVector[1]);
    double rz = R_DEG_TO_RAD(rotationVector[2]);

    RRMatrix R = RRMatrix::generateRotationMatrix(rx,ry,rz);

    foreach (uint i, nodeIDs)
    {
        this->getNode(i).transform(R,t,true);
        this->getNode(i).translate(rotationCenter);
    }
} /* RModel::rotateGeometry */


void RModel::scaleGeometry(const QSet<uint> &nodeIDs, const RR3Vector &scaleVector, const RR3Vector &scaleCenter)
{
    RLogger::info("Scale\n");
    RLogger::info("  Vector: %s\n",scaleVector.toString(true).toUtf8().constData());
    RLogger::info("  Center: %s\n",scaleCenter.toString(true).toUtf8().constData());

    foreach (uint i, nodeIDs)
    {
        this->getNode(i).translate(scaleCenter.getOpposite());
        this->getNode(i).scale(scaleVector);
        this->getNode(i).translate(scaleCenter);
    }
} /* RModel::scaleGeometry */


void RModel::scaleGeometry(double scaleFactor)
{
    RLogger::info("Scale\n");
    RLogger::info("  Factor: %g\n",scaleFactor);

    for (uint i=0;i<this->nodes.size();i++)
    {
        this->nodes[i].scale(scaleFactor);
    }
} /* RModel::scaleGeometry */


void RModel::translateGeometry(const QSet<uint> &nodeIDs, const RR3Vector &translateVector)
{
    RLogger::info("Translate\n");
    RLogger::info("  Vector: %s\n",translateVector.toString(true).toUtf8().constData());
    foreach (uint i, nodeIDs)
    {
        this->getNode(i).translate(translateVector);
    }
} /* RModel::translateGeometry */


/*************************************************************
 * Other methods                                             *
 *************************************************************/


RModelProblemTypeMask RModel::checkMesh(bool printOutput) const
{
    RModelProblemTypeMask problemType = R_MODEL_PROBLEM_NONE;

    // Points
    for (uint i=0;i<this->getNPoints();i++)
    {
        const RPoint &rPoint = this->getPoint(i);
        for (uint j=0;j<rPoint.size();j++)
        {
            uint elementID = rPoint.get(j);
            RElementType elementType = this->getElement(elementID).getType();
            if (!R_ELEMENT_TYPE_IS_POINT(elementType))
            {
                problemType |= R_MODEL_PROBLEM_INVALID_ELEMENT_TYPE;
                if (printOutput)
                {
                    RLogger::warning("Point element #%u (%u nodes) has an invalid type %d (%s)\n",elementID,this->getElement(elementID).size(),int(elementType),RElement::getName(elementType).toUtf8().constData());
                }
            }
        }
    }

    // Lines
    for (uint i=0;i<this->getNLines();i++)
    {
        const RLine &rLine = this->getLine(i);
        for (uint j=0;j<rLine.size();j++)
        {
            uint elementID = rLine.get(j);
            RElementType elementType = this->getElement(elementID).getType();
            if (!R_ELEMENT_TYPE_IS_LINE(elementType))
            {
                problemType |= R_MODEL_PROBLEM_INVALID_ELEMENT_TYPE;
                if (printOutput)
                {
                    RLogger::warning("Line element #%u (%u nodes) has an invalid type %d (%s)\n",elementID,this->getElement(elementID).size(),int(elementType),RElement::getName(elementType).toUtf8().constData());
                }
            }
        }
    }

    // Surfaces
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        const RSurface &rSurface = this->getSurface(i);
        for (uint j=0;j<rSurface.size();j++)
        {
            uint elementID = rSurface.get(j);
            RElementType elementType = this->getElement(elementID).getType();
            if (!R_ELEMENT_TYPE_IS_SURFACE(elementType))
            {
                problemType |= R_MODEL_PROBLEM_INVALID_ELEMENT_TYPE;
                if (printOutput)
                {
                    RLogger::warning("Surface element #%u (%u nodes) has an invalid type %d (%s)\n",elementID,this->getElement(elementID).size(),int(elementType),RElement::getName(elementType).toUtf8().constData());
                }
            }
        }
    }

    // Volumes
    for (uint i=0;i<this->getNVolumes();i++)
    {
        const RVolume &rVolume = this->getVolume(i);
        for (uint j=0;j<rVolume.size();j++)
        {
            uint elementID = rVolume.get(j);
            RElementType elementType = this->getElement(elementID).getType();
            if (!R_ELEMENT_TYPE_IS_VOLUME(elementType))
            {
                problemType |= R_MODEL_PROBLEM_INVALID_ELEMENT_TYPE;
                if (printOutput)
                {
                    RLogger::warning("Volume element #%u (%u nodes) has an invalid type %d (%s)\n",elementID,this->getElement(elementID).size(),int(elementType),RElement::getName(elementType).toUtf8().constData());
                }
            }
        }
    }

    // Check element neighbors.
#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(this->getNElements());i++)
    {
        const std::vector<uint> *pNeighbors = this->getNeighborIDs(uint(i));
        if (!pNeighbors)
        {
            continue;
        }
        for (uint j=0;j<pNeighbors->size();j++)
        {
            if (RElementGroup::getGroupType(this->getElement(uint(i)).getType())
                ==
                RElementGroup::getGroupType(this->getElement(pNeighbors->at(j)).getType()))
            {
                // TODO: Cross check for element neighbors.
            }
            else
            {
                problemType |= R_MODEL_PROBLEM_INVALID_NEIGHBORS;
                if (printOutput)
                {
                    RLogger::warning("Two neighboring elements %u and %u have incompatible types %d (%s) / %d (%s)\n",
                                     i,
                                     pNeighbors->at(j),
                                     int(this->getElement(uint(i)).getType()),
                                     RElement::getName(this->getElement(uint(i)).getType()).toUtf8().constData(),
                                     int(this->getElement(pNeighbors->at(j)).getType()),
                                     RElement::getName(this->getElement(pNeighbors->at(j)).getType()).toUtf8().constData());
                }
            }
        }
    }

    return problemType;
} /* RModel::checkMesh */


QVector<bool> RModel::findEdgeNodes() const
{
    RLogger::info("Finding edge nodes\n");
    RLogger::indent();
    RProgressInitialize("Finding edge nodes");

    QVector<bool> edgeNodes;

    QVector<uint> nodeCount;
    QVector<uint> nodeGroup;

    edgeNodes.resize(int(this->getNNodes()));
    edgeNodes.fill(true);
    nodeCount.resize(int(this->getNNodes()));
    nodeCount.fill(0);
    nodeGroup.resize(int(this->getNNodes()));
    nodeGroup.fill(0);

    uint64_t nodeGroupCounter = 1;

    uint64_t nNodeGroupCounter = this->getNPoints() + this->getNLines() + this->getNSurfaces() + this->getNVolumes();

    for (uint i=0;i<this->getNPoints();i++)
    {
        RProgressPrint(nodeGroupCounter,nNodeGroupCounter);
        const RPoint &point = this->getPoint(i);
        for (uint j=0;j<point.size();j++)
        {
            const RElement &element = this->getElement(point.get(j));
            for (uint k=0;k<element.size();k++)
            {
                int nodeID = int(element.getNodeId(k));
                if (nodeGroup[nodeID] != nodeGroupCounter)
                {
                    nodeGroup[nodeID] = nodeGroupCounter;
                    nodeCount[nodeID]++;
                }
            }
        }
        nodeGroupCounter++;
    }

    for (uint i=0;i<this->getNLines();i++)
    {
        RProgressPrint(nodeGroupCounter,nNodeGroupCounter);
        const RLine &line = this->getLine(i);
        for (uint j=0;j<line.size();j++)
        {
            const RElement &element = this->getElement(line.get(j));
            for (uint k=0;k<element.size();k++)
            {
                int nodeID = int(element.getNodeId(k));
                if (nodeGroup[nodeID] != nodeGroupCounter)
                {
                    nodeGroup[nodeID] = nodeGroupCounter;
                    nodeCount[nodeID]++;
                }
            }
        }
        nodeGroupCounter++;
    }

    for (uint i=0;i<this->getNSurfaces();i++)
    {
        RProgressPrint(nodeGroupCounter,nNodeGroupCounter);
        const RSurface &surface = this->getSurface(i);
        for (uint j=0;j<surface.size();j++)
        {
            const RElement &element = this->getElement(surface.get(j));
            for (uint k=0;k<element.size();k++)
            {
                int nodeID = int(element.getNodeId(k));
                if (nodeGroup[nodeID] != nodeGroupCounter)
                {
                    nodeGroup[nodeID] = nodeGroupCounter;
                    nodeCount[nodeID]++;
                }
            }
        }
        nodeGroupCounter++;
    }

    for (uint i=0;i<this->getNVolumes();i++)
    {
        RProgressPrint(nodeGroupCounter,nNodeGroupCounter);
        const RVolume &volume = this->getVolume(i);
        for (uint j=0;j<volume.size();j++)
        {
            const RElement &element = this->getElement(volume.get(j));
            for (uint k=0;k<element.size();k++)
            {
                int nodeID = int(element.getNodeId(k));
                if (nodeGroup[nodeID] != nodeGroupCounter)
                {
                    nodeGroup[nodeID] = nodeGroupCounter;
                    nodeCount[nodeID]++;
                }
            }
        }
        nodeGroupCounter++;
    }

    for (uint i=0;i<this->getNNodes();i++)
    {
        edgeNodes[int(i)] = (nodeCount[int(i)] > 1);
    }

    // Add to edge nodes element nodes which neighbor count is less than expected.
    if (this->surfaceNeigs.size() == this->getNElements())
    {
        for (uint i=0;i<this->getNSurfaces();i++)
        {
            const RSurface &rSurface = this->getSurface(i);
            for (uint j=0;j<rSurface.size();j++)
            {
                uint elementID = rSurface.get(j);
                const RElement &rElement = this->getElement(elementID);
                if (rElement.getNNeighbors(rElement.getType()) != this->surfaceNeigs[elementID].size())
                {
                    for (uint k=0;k<rElement.size();k++)
                    {
                        edgeNodes[int(rElement.getNodeId(k))] = true;
                    }
                }
            }
        }
    }
    if (this->volumeNeigs.size() == this->getNElements())
    {
        for (uint i=0;i<this->getNVolumes();i++)
        {
            const RVolume &rVolume = this->getVolume(i);
            for (uint j=0;j<rVolume.size();j++)
            {
                uint elementID = rVolume.get(j);
                const RElement &rElement = this->getElement(elementID);
                uint nEdges = rElement.getNEdgeElements();
                RBVector edgeBook(nEdges,false);
                for (uint k=0;k<this->volumeNeigs[elementID].size();k++)
                {
                    uint edgePosition = rElement.findEdgePositionForNeighborElement(this->getElement(this->volumeNeigs[elementID][k]));
                    if (edgePosition != RConstants::eod)
                    {
                        edgeBook[edgePosition] = true;
                    }
                }
                for (uint k=0;k<edgeBook.size();k++)
                {
                    if (edgeBook[k])
                    {
                        continue;
                    }
                    for (uint l=0;l<rElement.size();l++)
                    {
                        if (rElement.nodeIsOnEdge(l,k))
                        {
                            edgeNodes[int(rElement.getNodeId(l))] = true;
                        }
                    }
                }
            }
        }
    }

    RProgressFinalize();
    RLogger::unindent();

    return edgeNodes;
} /* RModel::findEdgeNodes */


struct LineElementItem
{
    uint id;
    uint n1;
    uint n2;
};


QList<uint> RModel::sortLineElements(const QList<RElement> &edges, uint firstID) const
{
    if (edges.size() == 0)
    {
        return QList<uint>();
    }

    QList<LineElementItem> items;

    QList<RElement> sortedEdges(edges);
    for (int i=0;i<sortedEdges.size();i++)
    {
        uint n1 = sortedEdges[i].getNodeId(0);
        uint n2 = sortedEdges[i].getNodeId(1);
        LineElementItem item;
        item.id = uint(i);
        item.n1 = RConstants::eod;
        item.n2 = RConstants::eod;
        for (int j=0;j<sortedEdges.size();j++)
        {
            if (i == j)
            {
                continue;
            }
            if (n1 == sortedEdges[j].getNodeId(0) || n2 == sortedEdges[j].getNodeId(1))
            {
                sortedEdges[j].swapNodeIds(0,1);
            }
            if (n1 == sortedEdges[j].getNodeId(1))
            {
                item.n1 = uint(j);
            }
            if (n2 == sortedEdges[j].getNodeId(0))
            {
                item.n2 = uint(j);
            }
            if (item.n1 != RConstants::eod &&item.n2 != RConstants::eod)
            {
                break;
            }
        }
        items.append(item);
    }

    // Find first node.
    uint firstItemID = 0;
    if (firstID != RConstants::eod)
    {
        firstItemID = firstID;
    }
    else
    {
        for (int i=0;i<items.size();i++)
        {
            if (items[i].n1 == RConstants::eod)
            {
                firstItemID = uint(i);
                break;
            }
        }
    }

    QList<uint> elementIDs;

    uint n = firstItemID;

    while (n != RConstants::eod)
    {
        elementIDs.append(items[int(n)].id);
        uint next = items[int(n)].n2;
        items[int(n)].n2 = RConstants::eod;
        n = next;
    }
    if (elementIDs.last() == elementIDs.first())
    {
        elementIDs.erase(elementIDs.constEnd()-1);
    }

    return elementIDs;
} /* RModel::sortLineElements */


QList<uint> RModel::findNodeEdgeRing(uint nodeID) const
{
    std::vector<uint> elementPositions = this->findElementPositionsByNodeId(nodeID);

    QList<RElement> edges;
    for (std::vector<uint>::reverse_iterator rIterEps = elementPositions.rbegin(); rIterEps != elementPositions.rend(); ++rIterEps)
    {
        std::vector<RElement> edgeElements = this->getElement(*rIterEps).generateEdgeElements();
        for (uint i=0;i<edgeElements.size();i++)
        {
            if (edgeElements[i].hasNodeId(nodeID) || !R_ELEMENT_TYPE_IS_LINE(edgeElements[i].getType()))
            {
                continue;
            }
            edges.append(edgeElements[i]);
        }
    }

    QList<uint> elementIDs = this->sortLineElements(edges);

    QList<uint> nodeIDs;
    nodeIDs.reserve(elementIDs.size());

    for (int i=0;i<elementIDs.size();i++)
    {
        nodeIDs.append(edges[int(elementIDs[i])].getNodeId(0));
    }

    return nodeIDs;
} /* RModel::findNodeEdgeRing */


double RModel::findMinimumNodeDistance() const
{
    if (this->getNNodes() < 2)
    {
        return 0.0;
    }

    double minDistance = 0.0;
    bool first = true;

    for (uint i=0;i<this->getNNodes()-1;i++)
    {
        for (uint j=i+1;j<this->getNNodes();j++)
        {
            double distance = this->getNode(i).getDistance(this->getNode(j));
            if (first)
            {
                minDistance = distance;
                first = false;
            }
            else
            {
                minDistance = std::min(minDistance,distance);
            }
        }
    }

    return minDistance;
} /* RModel::findShortestEdgeLength */


void RModel::createCut(RCut &rCut) const
{
    std::vector<uint> elementIDs;

    const std::vector<uint> &elementGroupIDs = rCut.getElementGroupIDs();
    for (uint i=0;i<elementGroupIDs.size();i++)
    {
        const RElementGroup *pGrp = this->getElementGroupPtr(elementGroupIDs[i]);
        if (pGrp)
        {
            for (uint j=0;j<pGrp->size();j++)
            {
                elementIDs.push_back(pGrp->get(j));
            }
        }
    }

    rCut.clear();

#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(elementIDs.size());i++)
    {
        const RElement &element = this->getElement(elementIDs[uint(i)]);

        RInterpolatedElement iElement = element.createInterpolatedElement(rCut.getPlane(),this->getNodes(),elementIDs[uint(i)]);
        if (iElement.size() > 0)
        {
#pragma omp critical
            {
                rCut.push_back(iElement);
            }
        }
    }
} /* RModel::createCut */


void RModel::createIso(RIso &rIso) const
{
    std::vector<uint> elementIDs;

    const std::vector<uint> &elementGroupIDs = rIso.getElementGroupIDs();
    for (uint i=0;i<elementGroupIDs.size();i++)
    {
        const RElementGroup *pGrp = this->getElementGroupPtr(elementGroupIDs[i]);
        if (pGrp)
        {
            for (uint j=0;j<pGrp->size();j++)
            {
                elementIDs.push_back(pGrp->get(j));
            }
        }
    }

    rIso.clear();

    uint variablePosition = this->findVariable(rIso.getVariableType());
    if (variablePosition == RConstants::eod)
    {
        return;
    }

    const RVariable &rVariable = this->getVariable(variablePosition);

#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(elementIDs.size());i++)
    {
        const RElement &rElement = this->getElement(elementIDs[uint(i)]);
        std::vector<double> nodeValues;
        nodeValues.resize(rElement.size(),0.0);
        for (uint j=0;j<rElement.size();j++)
        {
            if (rVariable.getApplyType() == R_VARIABLE_APPLY_NODE)
            {
                nodeValues[j] = rVariable.getValue(rElement.getNodeId(j));
            }
            else if (rVariable.getApplyType() == R_VARIABLE_APPLY_ELEMENT)
            {
                nodeValues[j] = rVariable.getValue(elementIDs[uint(i)]);
            }
        }

        RInterpolatedElement iElement = rElement.createInterpolatedElement(rIso.getVariableValue(),nodeValues,this->getNodes(),elementIDs[uint(i)]);
        if (iElement.size() > 0)
        {
#pragma omp critical
            {
                rIso.push_back(iElement);
            }
        }
    }
} /* RModel::createIso */


void RModel::createStreamLine(RStreamLine &rStreamLine) const
{
    rStreamLine.clear();

    uint variablePosition = this->findVariable(rStreamLine.getVariableType());
    if (variablePosition == RConstants::eod)
    {
        return;
    }
    const RVariable &rVariable = this->getVariable(variablePosition);

    RNode startNode(rStreamLine.getPosition());

    // Find starting element.
    uint pointElementID = RConstants::eod;
    uint lineElementID = RConstants::eod;
    uint surfaceElementID = RConstants::eod;
    uint volumeElementID = RConstants::eod;

#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(this->getNElements());i++)
    {
        const RElement &rElement = this->getElement(uint(i));

        if (R_ELEMENT_TYPE_IS_POINT(rElement.getType()) &&pointElementID == RConstants::eod)
        {
            if (rElement.isInside(this->getNodes(),startNode))
            {
                pointElementID = uint(i);
            }
        }
        if (R_ELEMENT_TYPE_IS_LINE(rElement.getType()) &&lineElementID == RConstants::eod)
        {
            if (rElement.isInside(this->getNodes(),startNode))
            {
                lineElementID = uint(i);
            }
        }
        if (R_ELEMENT_TYPE_IS_SURFACE(rElement.getType()) &&surfaceElementID == RConstants::eod)
        {
            if (rElement.isInside(this->getNodes(),startNode))
            {
                surfaceElementID = uint(i);
            }
        }
        if (R_ELEMENT_TYPE_IS_VOLUME(rElement.getType()) &&volumeElementID == RConstants::eod)
        {
            if (rElement.isInside(this->getNodes(),startNode))
            {
                volumeElementID = uint(i);
            }
        }
    }

    uint elementID = RConstants::eod;

    elementID = (pointElementID != RConstants::eod) ? pointElementID : elementID;
    elementID = (lineElementID != RConstants::eod) ? lineElementID : elementID;
    elementID = (surfaceElementID != RConstants::eod) ? surfaceElementID : elementID;
    elementID = (volumeElementID != RConstants::eod) ? volumeElementID : elementID;

    if (elementID == RConstants::eod)
    {
        RLogger::warning("Could not find start of the stream line \'%s\'\n",this->getName().toUtf8().constData());
        return;
    }

    if (RStreamLineTracer(*this,rVariable).trace(elementID,rStreamLine) == RStreamLineTracer::LimitReached)
    {
        RLogger::warning("Stream line \'%s\' does not leave the model and was ended\n",rStreamLine.getName().toUtf8().constData());
    }
} /* RModel::createStreamLine */


void RModel::createDependentEntities()
{
    for (uint i=0;i<this->getNCuts();i++)
    {
        this->createCut(this->getCut(i));
    }
    for (uint i=0;i<this->getNIsos();i++)
    {
        this->createIso(this->getIso(i));
    }
    for (uint i=0;i<this->getNStreamLines();i++)
    {
        this->createStreamLine(this->getStreamLine(i));
    }
} /* RModel::createDependentEntities */


uint RModel::getNeighbor(uint elementID, uint neighborPosition) const
{
    const std::vector<uint> *pNeighbors = this->getNeighborIDs(elementID);

    if (!pNeighbors)
    {
        return RConstants::eod;
    }

    for (uint i=0;i<pNeighbors->size();i++)
    {
        uint neighborID = pNeighbors->at(i);

        if (this->getElement(elementID).findEdgePositionForNeighborElement(this->getElement(neighborID)) == neighborPosition)
        {
            return neighborID;
        }
    }

    return RConstants::eod;
} /* RModel::getNeighbor */


const std::vector<uint> *RModel::getNeighborIDs(uint elementID) const
{
    switch (this->getElement(elementID).getType())
    {
        case R_ELEMENT_TRI1:
        case R_ELEMENT_TRI2:
        case R_ELEMENT_QUAD1:
        case R_ELEMENT_QUAD2:
        {
            if (this->surfaceNeigs.size() != this->getNElements())
            {
                return nullptr;
            }
            return &this->surfaceNeigs[elementID];
        }
        case R_ELEMENT_TETRA1:
        case R_ELEMENT_TETRA2:
        {
            if (this->volumeNeigs.size() != this->getNElements())
            {
                return nullptr;
            }
            return &this->volumeNeigs[elementID];
        }
        default:
        {
            return nullptr;
        }
    }
} /* RModel::getNeighborIDs */


void RModel::setSurfaceNeighbors(const std::vector<RUVector> &surfaceNeigs)
{
    R_ERROR_ASSERT (surfaceNeigs.size() == this->getNElements());
    this->surfaceNeigs = surfaceNeigs;
} /* RModel::setSurfaceNeighbors */


void RModel::setVolumeNeighbors(const std::vector<RUVector> &volumeNeigs)
{
    R_ERROR_ASSERT (volumeNeigs.size() == this->getNElements());
    this->volumeNeigs = volumeNeigs;
} /* RModel::setVolumeNeighbors */


void RModel::clearSurfaceNeighbors()
{
    this->surfaceNeigs.clear();
} /* RModel::clearSurfaceNeighbors */


void RModel::clearVolumeNeighbors()
{
    this->volumeNeigs.clear();
} /* RModel::clearVolumeNeighbors */


//! Find smallest angle of element (in radians) and nodes of its shortest edge, which are merged to fix it.
//! Return zero if corner nodes coincide and negative value if element has no angle.
static double findSliverAngle(const std::vector<RNode> &nodes, const RElement &rElement, uint &n1, uint &n2)
{
    double lMin = 0.0;
    bool firstTime = true;
    n1 = n2 = RConstants::eod;
    // Shape of an element is given by its corner nodes, nodes in the middle of edges would halve the shortest one.
    const uint nCorners = RElement::getNCornerNodes(rElement.getType());
    for (uint j=0;j<nCorners;j++)
    {
        for (uint k=j+1;k<nCorners;k++)
        {
            double distance = nodes[rElement.getNodeId(j)].getDistance(nodes[rElement.getNodeId(k)]);
            if (firstTime || lMin > distance)
            {
                lMin = distance;
                n1 = rElement.getNodeId(j);
                n2 = rElement.getNodeId(k);
                firstTime = false;
            }
        }
    }

    if (n1 == RConstants::eod || n2 == RConstants::eod || n1 == n2)
    {
        return -1.0;
    }

    if (lMin <= RConstants::eps)
    {
        return 0.0;
    }

    double angle = 0.0;
    return rElement.findMinAngle(nodes,angle) ? angle : -1.0;
} /* findSliverAngle */


bool RModel::isSliverAngle(double angle, double minAngle)
{
    // Fully degenerate element (zero angle) is a sliver for any limit.
    return (angle >= 0.0 && (angle == 0.0 || angle < minAngle));
} /* RModel::isSliverAngle */


double RModel::findElementMinAngle(uint elementID) const
{
    uint n1, n2;
    return findSliverAngle(this->nodes,this->getElement(elementID),n1,n2);
} /* RModel::findElementMinAngle */


//! Check whether element is a sliver (see RModel::isSliverAngle) and return nodes of its shortest edge.
static bool findSliverEdge(const std::vector<RNode> &nodes, const RElement &rElement, double minAngle, uint &n1, uint &n2)
{
    return RModel::isSliverAngle(findSliverAngle(nodes,rElement,n1,n2),minAngle);
} /* findSliverEdge */

uint RModel::fixSliverElements(double minAngle, double maxDeviation, uint *nRemaining)
{
    RLogger::info("Fixing sliver elements\n");
    RLogger::indent();
    QScopeGuard indentGuard([]{ RLogger::unindent(); });
    RLogger::info("Minimum angle = %g deg\n",R_RAD_TO_DEG(minAngle));

    uint nFixed = 0;

    // Coincident nodes may be merged without changing the shape.
    std::vector<RElementType> originalTypes(this->getNElements());
    for (uint i=0;i<this->getNElements();i++)
    {
        originalTypes[i] = this->getElement(i).getType();
    }
    for (uint i=0;i<this->getNElements();i++)
    {
        while (true)
        {
            uint n1 = RConstants::eod;
            uint n2 = RConstants::eod;
            if (findSliverAngle(this->nodes,this->getElement(i),n1,n2) < 0.0 ||
                this->getNode(n1).getDistance(this->getNode(n2)) > RConstants::eps)
            {
                break;
            }
            const uint nNodes = this->getNNodes();
            this->mergeNodes(n1,n2,true,true);
            if (this->getNNodes() == nNodes)
            {
                break;
            }
        }
    }
    // Remove elements which have lost their dimension (quadrilateral may become a triangle).
    QList<uint> collapsedIDs;
    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        const RElementType type = rElement.getType();
        if (type == originalTypes[i] && !rElement.hasDuplicateNodes())
        {
            continue;
        }
        nFixed++;
        if (rElement.hasDuplicateNodes() ||
            R_ELEMENT_TYPE_IS_SURFACE(type) != R_ELEMENT_TYPE_IS_SURFACE(originalTypes[i]) ||
            R_ELEMENT_TYPE_IS_VOLUME(type) != R_ELEMENT_TYPE_IS_VOLUME(originalTypes[i]))
        {
            collapsedIDs.push_back(i);
        }
    }
    if (!collapsedIDs.isEmpty())
    {
        this->removeElements(collapsedIDs,false);
    }

    // Slivers among surface triangles.
    std::vector<uint> surfaceIDs;
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        surfaceIDs.push_back(i);
    }
    std::vector<uint> elementSurfaces;
    std::vector<RSurfaceReconstructor::Triangle> triangles;
    std::vector<bool> lockedNodes;
    std::vector<std::pair<uint,uint>> lockedEdges;
    this->findSurfaceTriangles(surfaceIDs,true,elementSurfaces,triangles,lockedNodes,lockedEdges);

    const uint nSlivers = uint(this->findSliverElements(minAngle).size());
    if (nSlivers > 0 && !triangles.empty())
    {
        RSurfaceRemesher::Options options;
        options.maxDeviation = maxDeviation;
        RSurfaceRemesher remesher(this->nodes,triangles,lockedNodes,lockedEdges,options);
        RSurfaceRemesher::Statistics statistics;
        const std::vector<RSurfaceRemesher::Triangle> newTriangles = remesher.fixSlivers(minAngle,statistics);
        if (statistics.nCollapsedEdges + statistics.nFlippedEdges > 0)
        {
            this->replaceSurfaceTriangles(elementSurfaces,remesher.getMovedNodes(),remesher.getNewNodes(),newTriangles);
        }
    }

    this->fixElementGroupRelations();

    const uint nLeft = uint(this->findSliverElements(minAngle).size());
    nFixed += (nSlivers > nLeft) ? nSlivers - nLeft : 0;
    if (nRemaining)
    {
        *nRemaining = nLeft;
    }
    return nFixed;
} /* RModel::fixSliverElements */


uint RModel::fixElementGroupRelations()
{
    RLogger::info("Moving elements to apropriate groups.\n");
    RLogger::indent();

    RPoint pointGroup;
    RLine lineGroup;
    RSurface surfaceGroup;

    pointGroup.setName("Downgraded");
    lineGroup.setName("Downgraded");
    surfaceGroup.setName("Downgraded");

    uint nAffected = 0;

    // Move elements to appropriate groups.
    for (uint i=0;i<this->getNLines();i++)
    {
        RLine &rLine = this->getLine(i);
        for (uint j=0;j<rLine.size();j++)
        {
            uint elementID = rLine.get(j);
            if (R_ELEMENT_TYPE_IS_POINT(this->getElement(elementID).getType()))
            {
                rLine.remove(j);
                pointGroup.add(elementID);
                j--;
                nAffected++;
            }
        }
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        RSurface &rSurface = this->getSurface(i);
        for (uint j=0;j<rSurface.size();j++)
        {
            uint elementID = rSurface.get(j);
            if (R_ELEMENT_TYPE_IS_POINT(this->getElement(elementID).getType()))
            {
                rSurface.remove(j);
                pointGroup.add(elementID);
                j--;
                nAffected++;
            }
            else if (R_ELEMENT_TYPE_IS_LINE(this->getElement(elementID).getType()))
            {
                rSurface.remove(j);
                lineGroup.add(elementID);
                j--;
                nAffected++;
            }
        }
    }
    for (uint i=0;i<this->getNVolumes();i++)
    {
        RVolume &rVolume = this->getVolume(i);
        for (uint j=0;j<rVolume.size();j++)
        {
            uint elementID = rVolume.get(j);
            if (R_ELEMENT_TYPE_IS_POINT(this->getElement(elementID).getType()))
            {
                rVolume.remove(j);
                pointGroup.add(elementID);
                j--;
                nAffected++;
            }
            else if (R_ELEMENT_TYPE_IS_LINE(this->getElement(elementID).getType()))
            {
                rVolume.remove(j);
                lineGroup.add(elementID);
                j--;
                nAffected++;
            }
            else if (R_ELEMENT_TYPE_IS_SURFACE(this->getElement(elementID).getType()))
            {
                rVolume.remove(j);
                surfaceGroup.add(elementID);
                j--;
                nAffected++;
            }
        }
    }

    if (pointGroup.size() > 0)
    {
        this->addPoint(pointGroup);
    }
    if (lineGroup.size() > 0)
    {
        this->addLine(lineGroup);
    }
    if (surfaceGroup.size() > 0)
    {
        this->addSurface(surfaceGroup);
    }

    for (uint i=0;i<this->getNPoints();i++)
    {
        if (this->getPoint(i).size() == 0)
        {
            this->removePoint(i);
            i--;
        }
    }
    for (uint i=0;i<this->getNLines();i++)
    {
        if (this->getLine(i).size() == 0)
        {
            this->removeLine(i);
            i--;
        }
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        if (this->getSurface(i).size() == 0)
        {
            this->removeSurface(i);
            i--;
        }
    }
    for (uint i=0;i<this->getNVolumes();i++)
    {
        if (this->getVolume(i).size() == 0)
        {
            this->removeVolume(i);
            i--;
        }
    }
    RLogger::info("Number of affected elements: %u\n",nAffected);
    RLogger::unindent();

    return nAffected;
}

QList<uint> RModel::findSliverElements(double minAngle) const
{
    RLogger::info("Finding sliver elements\n");
    RLogger::indent();
    RLogger::info("Minimum angle = %g deg\n",R_RAD_TO_DEG(minAngle));

    QList<uint> elementIDs;

    for (uint i=0;i<this->getNElements();i++)
    {
        uint n1 = RConstants::eod;
        uint n2 = RConstants::eod;
        if (findSliverEdge(this->nodes,this->getElement(i),minAngle,n1,n2))
        {
            elementIDs.append(i);
        }
    }

    RLogger::unindent();

    return elementIDs;
} /* RModel::findSliverElements */

static void printIntersectionSearchStatistics(const RIntersectionSearch::Statistics &statistics)
{
    RLogger::info("Intersection search: %llu candidate pairs, %llu geometry tests (preparation %.3f s, search %.3f s).\n",
                  static_cast<unsigned long long>(statistics.candidates), static_cast<unsigned long long>(statistics.tests),
                  statistics.preparationSeconds, statistics.searchSeconds);
}

QList<uint> RModel::findIntersectedElements() const
{
    RLogger::info("Finding intersected elements\n");
    RLogger::indent();
    bool complete = false;
    const auto finish = qScopeGuard([&]()
                                    {
                                        RProgressFinalize(complete ? QString("Done") : QString());
                                        RLogger::unindent();
                                    });
    RProgressInitialize("Finding intersected elements", true);
    std::vector<uint> ids(this->getNElements());
    std::iota(ids.begin(), ids.end(), uint(0));
    const RIntersectionSearch search(this->getElements(), this->getNodes(), ids);
    RProgressInitialize("Finding intersected elements");
    RIntersectionSearch::Statistics statistics;
    const auto flags = search.detect(&statistics);
    printIntersectionSearchStatistics(statistics);
    QList<uint> result;
    for (size_t i = 0; i < flags.size(); i++)
    {
        if (flags[i])
        {
            result.append(uint(i));
        }
    }
    complete = true;
    return result;
} /* RModel::findIntersectedElements */

uint RModel::breakIntersectedElements(uint nIterations)
{
    std::vector<uint> elementIDs;
    uint ne = this->getNElements();
    elementIDs.resize(ne);
    for (uint i=0;i<ne;i++)
    {
        elementIDs[i] = i;
    }
    return this->breakIntersectedElements(nIterations,elementIDs);
} /* RModel::breakIntersectedElements */


uint RModel::breakIntersectedElements(uint nIterations, const std::vector<uint> &elementIDs)
{
    uint oldNNodes = this->getNNodes();
    uint nIntersected = 0;
    uint iteration = 0;

    // Geometric tolerance - the distance below which two points are taken for
    // one and the same point. It is relative to the size of the model so that
    // it does not depend on the units the model is built in, and so that it
    // stays above the rounding error of the intersection arithmetic which
    // produced the points - an absolute value of a few hundred machine epsilons
    // is at or below that error for anything but a model of unit size. One part
    // in 1e9 of the model size is still orders of magnitude below any real
    // feature, so it can not collapse geometry which is meant to be there.
    double xmin = 0.0, xmax = 0.0, ymin = 0.0, ymax = 0.0, zmin = 0.0, zmax = 0.0;
    this->findNodeLimits(xmin,xmax,ymin,ymax,zmin,zmax);
    double modelSize = RR3Vector(xmax-xmin,ymax-ymin,zmax-zmin).length();

    double tolerance = 1.0e-9 * modelSize;

    // Keep the tolerance well below the resolution of the mesh so that it can
    // not weld geometry which is meant to be there. A model with a large
    // bounding box and small features would otherwise be given a tolerance of
    // the order of those features.
    double shortestDistance = 0.0;
    bool shortestDistanceFound = false;
    for (uint i=0;i<elementIDs.size();i++)
    {
        const RElement &rElement = this->getElement(elementIDs[i]);
        for (uint j=0;j<rElement.size();j++)
        {
            for (uint k=j+1;k<rElement.size();k++)
            {
                double distance = this->getNode(rElement.getNodeId(j)).getDistance(this->getNode(rElement.getNodeId(k)));
                if (distance > 0.0 && (!shortestDistanceFound || distance < shortestDistance))
                {
                    shortestDistance = distance;
                    shortestDistanceFound = true;
                }
            }
        }
    }
    if (shortestDistanceFound && tolerance > shortestDistance/1000.0)
    {
        tolerance = shortestDistance/1000.0;
    }

    // Never go below what the arithmetic can resolve.
    double minimumTolerance = RConstants::findMachineDoubleEpsilon()*100;
    if (tolerance < minimumTolerance)
    {
        tolerance = minimumTolerance;
    }
    RLogger::info("Geometric tolerance = %g (model size = %g, shortest element distance = %g).\n",
                  tolerance,modelSize,shortestDistance);

    std::vector<uint> bElementIDs(elementIDs);
    // Breaking an element does not necessarily separate it from the element it
    // intersects, so the count of intersected elements is watched to tell a run
    // which is still converging from one which is repeating itself.
    uint nIntersectedFoundPrevious = RConstants::eod;
    uint nStagnantIterations = 0;
    // Duplicate point elements can not be degenerated the way the others are -
    // they are collected here and removed together with the degenerated ones.
    // Element IDs stay valid because nothing is removed until the loop is over.
    std::set<uint> dPointElementIDs;

    while (iteration < nIterations)
    {
        bool intersectionFound = false;

        iteration++;
        RLogger::info("Iteration %u of %u\n",iteration,nIterations);
        RLogger::indent();

        std::vector< QList<RR3Vector> > intersectionPoints;
        intersectionPoints.resize(bElementIDs.size());

        // One read-only index and parallel team per iteration. Splitting below
        // changes the geometry, so the next iteration builds a fresh index.
        RLogger::info("Finding intersection points\n");
        RLogger::indent();
        {
            bool complete = false;
            const auto finish = qScopeGuard([&]()
                                            {
                                                RProgressFinalize(complete ? QString("Done") : QString());
                                                RLogger::unindent();
                                            });
            RProgressPrintToLog(false);
            RProgressInitialize("Finding intersection points", true);
            const RIntersectionSearch search(this->getElements(), this->getNodes(), bElementIDs, true);
            RProgressInitialize("Finding intersection points");
            RIntersectionSearch::Statistics statistics;
            intersectionPoints = search.findPoints(tolerance, &statistics);
            printIntersectionSearchStatistics(statistics);
            intersectionFound = std::any_of(intersectionPoints.begin(), intersectionPoints.end(),
                                            [](const QList<RR3Vector> &points)
                                            {
                                                return !points.empty();
                                            });
            complete = true;
        }

        uint nIntersectedFound = 0;

        if (!intersectionFound)
        {
            RLogger::info("No intersections were found.\n");
            RLogger::unindent();
            break;
        }
        else
        {
            for (uint i=0;i<intersectionPoints.size();i++)
            {
                if (intersectionPoints[i].size() > 0)
                {
                    nIntersectedFound++;
                }
            }
            RLogger::info("Number of intersected elements found = %d.\n", nIntersectedFound);
        }

        // Create element -> group book.
        RLogger::info("Creating element to group map\n");
        RLogger::indent();
        std::vector<uint> elementGroupBook;
        elementGroupBook.resize(this->getNElements(),RConstants::eod);

        for (uint i=0;i<this->getNPoints();i++)
        {
            for (uint j=0;j<this->getPoint(i).size();j++)
            {
                elementGroupBook[this->getPoint(i).get(j)] = i;
            }
        }
        for (uint i=0;i<this->getNLines();i++)
        {
            for (uint j=0;j<this->getLine(i).size();j++)
            {
                elementGroupBook[this->getLine(i).get(j)] = i;
            }
        }
        for (uint i=0;i<this->getNSurfaces();i++)
        {
            for (uint j=0;j<this->getSurface(i).size();j++)
            {
                elementGroupBook[this->getSurface(i).get(j)] = i;
            }
        }
        for (uint i=0;i<this->getNVolumes();i++)
        {
            for (uint j=0;j<this->getVolume(i).size();j++)
            {
                elementGroupBook[this->getVolume(i).get(j)] = i;
            }
        }
        RLogger::unindent();

        // Break intersected elements.
        RLogger::info("Breaking intersected elements\n");
        RLogger::indent();

        uint nIntersectedOld = nIntersected;

        RProgressPrintToLog(false);
        RProgressInitialize("Breaking intersected elemets");
        for (uint i=0;i<intersectionPoints.size();i++)
        {
            RProgressPrint(i,uint(intersectionPoints.size()));
            if (intersectionPoints[i].size() > 0)
            {
                std::vector<uint> breakNodeIDs;

                QList<RR3Vector>::const_iterator iter;
                for (iter=intersectionPoints[i].constBegin();iter!=intersectionPoints[i].constEnd();++iter)
                {
                    this->addNode(RNode((*iter)[0],(*iter)[1],(*iter)[2]));
                    breakNodeIDs.push_back(this->getNNodes() - 1);
                }

                std::vector<RElement> newElements;

                this->getElement(bElementIDs[i]).breakWithNodes(this->getNodes(),breakNodeIDs,newElements);
                if (newElements.size() > 0)
                {
                    for (uint j=0;j<newElements.size();j++)
                    {
                        this->addElement(newElements[j],
                                         elementGroupBook[bElementIDs[i]] != RConstants::eod,
                                         elementGroupBook[bElementIDs[i]]);
                        bElementIDs.push_back(this->getNElements()-1);
                    }
                    nIntersected++;
                }
            }
        }

        RProgressFinalize("Done");
        uint nBroken = nIntersected - nIntersectedOld;
        RLogger::info("Number of elements that were broken = %u of %u.\n",nBroken,nIntersectedFound);
        RLogger::unindent();

        bool elementBroken = (nBroken > 0);

        // Merge near/duplicate nodes.
        RLogger::info("Merging near/duplicate nodes\n");
        RLogger::indent();
        uint nMerged = 0;
        // Counting down from the node count rather than from the last index -
        // "i = getNNodes()-1" underflows on a model with no nodes, and the
        // "i >= oldNNodes" test can never fail when oldNNodes is zero, so the
        // index wraps around instead of the loop ending.
        for (uint i=this->getNNodes();i>oldNNodes;i--)
        {
            uint nodeID = i - 1;
            uint nId = this->findNearNode(this->getNode(nodeID),tolerance,false,nodeID);
            if (nId != RConstants::eod)
            {
                this->mergeNodes(nId,nodeID,false,false);
                nMerged ++;
            }
        }
        RLogger::info("Merged near/duplicate nodes = %u\n",nMerged);
        RLogger::unindent();

        // Remove duplicate elements / making them having duplicate nodes (degenerated).
        RLogger::info("Removing duplicate elements\n");
        RLogger::indent();

        for (uint i=0;i<bElementIDs.size();i++)
        {
            const RElement &rElement1 = this->getElement(bElementIDs[i]);
            if (rElement1.hasDuplicateNodes())
            {
                continue;
            }
            for (uint j=i+1;j<bElementIDs.size();j++)
            {
                RElement &rElement2 = this->getElement(bElementIDs[j]);
                if (rElement1 == rElement2)
                {
                    if (rElement2.size() > 1)
                    {
                        rElement2.setNodeId(1,rElement2.getNodeId(0));
                    }
                    else
                    {
                        // A point element has no second node to fold onto the
                        // first, so it can not be marked by degenerating it.
                        dPointElementIDs.insert(bElementIDs[j]);
                    }
                }
            }
        }

        RLogger::unindent();

        RLogger::unindent();

        // Intersections were found but not one of them could be broken. The
        // merge above has put the model back the way it was, so every further
        // iteration would repeat this one - stop instead of running the whole
        // iteration count to arrive at the same place.
        if (!elementBroken)
        {
            RLogger::warning("Intersections were found but no element could be broken - stopping after %u of %u iterations.\n",
                             iteration,nIterations);
            break;
        }

        // Elements were broken, but breaking them left just as many of them
        // intersected as before. Breaking an element re-triangulates it without
        // forcing the intersection line to become an edge, so the pieces can
        // keep crossing the element they intersect however often this is
        // repeated. Three iterations at the same count is a repeating one.
        if (nIntersectedFound == nIntersectedFoundPrevious)
        {
            nStagnantIterations++;
        }
        else
        {
            nStagnantIterations = 0;
        }
        nIntersectedFoundPrevious = nIntersectedFound;

        if (nStagnantIterations >= 2)
        {
            RLogger::warning("Number of intersected elements stays at %u - stopping after %u of %u iterations.\n",
                             nIntersectedFound,iteration,nIterations);
            break;
        }
    }

    // Remove degenerated elements.
    RLogger::info("Removing degenerated elements\n");
    RLogger::indent();
    QList<uint> dElementIDs;
    for (uint i=0;i<this->getNElements();i++)
    {
        if (this->getElement(i).hasDuplicateNodes())
        {
            dElementIDs.push_back(i);
        }
    }
    // A point element never has duplicate nodes, so the duplicates found above
    // are added here. The two sets can not overlap.
    for (std::set<uint>::const_iterator it=dPointElementIDs.begin();it!=dPointElementIDs.end();++it)
    {
        dElementIDs.push_back(*it);
    }
    this->removeElements(dElementIDs,false);
    RLogger::unindent();

    return nIntersected;
} /* RModel::breakIntersectedElements */


bool RModel::boolDifference(uint nIterations, QList<uint> surfaceEntityIDs, uint cuttingSurfaceEntityId)
{
    // First check if all surfaces form closed surface.
    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        if (!this->checkIfSurfaceIsClosed(surfaceEntityIDs[i]))
        {
            throw RError(RError::Type::Application,R_ERROR_REF,"Cut surface \'%s\' is not closed.\n",this->getSurface(surfaceEntityIDs[i]).getName().toUtf8().constData());
        }
    }
    if (!this->checkIfSurfaceIsClosed(cuttingSurfaceEntityId))
    {
        throw RError(RError::Type::Application,R_ERROR_REF,"Cutting surface \'%s\' is not closed.\n",this->getSurface(cuttingSurfaceEntityId).getName().toUtf8().constData());
    }

    // Backup arrays
    std::vector <RNode> nodesBkp(this->nodes);
    std::vector <RElement> elementsBkp(this->elements);
    RSurface cuttingSurfaceBkp(this->getSurface(cuttingSurfaceEntityId));
    std::vector<RSurface> surfacesBkp;
    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        surfacesBkp.push_back(this->getSurface(surfaceEntityIDs[i]));
    }

    // Break intersected elemements
    try
    {
        std::vector<uint> allSurfaceEntityIDs;
        allSurfaceEntityIDs.push_back(cuttingSurfaceEntityId);
        for (int i=0;i<surfaceEntityIDs.size();i++)
        {
            allSurfaceEntityIDs.push_back(surfaceEntityIDs[i]);
        }
        uint nIntersected = this->breakIntersectedElements(nIterations,this->findElementIDs(R_ENTITY_GROUP_SURFACE,allSurfaceEntityIDs));
        if (nIntersected == 0)
        {
            RLogger::info("No intersections were found\n.");
        }
    }
    catch (const RError &error)
    {
        throw RError(RError::Type::Application,R_ERROR_REF,"Failed to break intersected elements. %s", error.getMessage().toUtf8().constData());
    }

    // Remove elements
    std::vector<bool> elementRemoveBook;
    elementRemoveBook.resize(this->getNElements(),true);

    const RSurface &rCuttingSurface = this->getSurface(cuttingSurfaceEntityId);

    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        const RSurface &rSurface = this->getSurface(surfaceEntityIDs[i]);

        std::vector<RR3Vector> elementCenters;
        std::vector<bool> insideBook;

        // Remove elements from cutted surface
        elementCenters.resize(rSurface.size());

        for (uint j=0;j<rSurface.size();j++)
        {
            this->getElement(rSurface.get(j)).findCenter(this->nodes,elementCenters[j][0],elementCenters[j][1],elementCenters[j][2]);
        }
        try
        {
            insideBook = cuttingSurfaceBkp.pointsInside(nodesBkp,elementsBkp,elementCenters,true);
        }
        catch (const RError &error)
        {
            throw RError(RError::Type::Application,R_ERROR_REF,"Failed to check if element centers are inside surface. %s",
                         error.getMessage().toUtf8().constData());
        }

        for (uint j=0;j<rSurface.size();j++)
        {
            if (!insideBook[j])
            {
                elementRemoveBook[rSurface.get(j)] = false;
            }
        }

        // Remove elements from cutting surface
        elementCenters.resize(rCuttingSurface.size());

        for (uint j=0;j<rCuttingSurface.size();j++)
        {
            this->getElement(rCuttingSurface.get(j)).findCenter(this->nodes,elementCenters[j][0],elementCenters[j][1],elementCenters[j][2]);
        }

        try
        {
            insideBook = surfacesBkp[uint(i)].pointsInside(nodesBkp,elementsBkp,elementCenters,false);
        }
        catch (const RError &error)
        {
            throw RError(RError::Type::Application,R_ERROR_REF,"Failed to check if element centers are inside surface. %s",
                         error.getMessage().toUtf8().constData());
        }

        for (uint j=0;j<rCuttingSurface.size();j++)
        {
            if (insideBook[j])
            {
                elementRemoveBook[rCuttingSurface.get(j)] = false;
            }
        }
    }

    QList<uint> elementsToRemove;
    for (uint i=0;i<elementRemoveBook.size();i++)
    {
        if (elementRemoveBook[i])
        {
            elementsToRemove.push_back(i);
        }
    }

    this->removeElements(elementsToRemove,false);

    return (elementsToRemove.size() > 0);
} /* RModel::boolDifference */


bool RModel::boolIntersection(uint nIterations, QList<uint> surfaceEntityIDs)
{
    // Backup arrays
    std::vector<RNode> nodesBkp(this->nodes);
    std::vector<RElement> elementsBkp(this->elements);
    std::vector<RSurface> surfacesBkp;
    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        surfacesBkp.push_back(this->getSurface(surfaceEntityIDs[i]));
    }

    // Break intersected elemements
    try
    {
        uint nIntersected = this->breakIntersectedElements(nIterations,this->findElementIDs(R_ENTITY_GROUP_SURFACE,std::vector<uint>(surfaceEntityIDs.begin(),surfaceEntityIDs.end())));
        if (nIntersected == 0)
        {
            RLogger::info("No intersections were found\n.");
        }
    }
    catch (const RError &error)
    {
        throw RError(RError::Type::Application,R_ERROR_REF,"Failed to break intersected elements. %s", error.getMessage().toUtf8().constData());
    }

    // Remove elements
    QList<uint> elementIDsSet;
    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        for (int j=0;j<surfaceEntityIDs.size();j++)
        {
            if (i == j)
            {
                continue;
            }
            const RSurface &rSurface = this->getSurface(surfaceEntityIDs[j]);

            std::vector<RR3Vector> elementCenters;
            elementCenters.resize(rSurface.size());

            for (uint k=0;k<rSurface.size();k++)
            {
                this->getElement(rSurface.get(k)).findCenter(this->nodes,elementCenters[k][0],elementCenters[k][1],elementCenters[k][2]);
            }

            std::vector<bool> insideBook;
            try
            {
                insideBook = surfacesBkp[uint(i)].pointsInside(nodesBkp,elementsBkp,elementCenters,true);
            }
            catch (const RError &error)
            {
                throw RError(RError::Type::Application,R_ERROR_REF,"Failed to check if element centers are inside surface. %s",
                             error.getMessage().toUtf8().constData());
            }

            for (uint k=0;k<rSurface.size();k++)
            {
                if (!insideBook[k])
                {
                    elementIDsSet.append(rSurface.get(k));
                }
            }
        }
    }

    QList<uint> elementsToRemove;
    elementsToRemove.reserve(int(elementIDsSet.size()));

    QList<uint>::const_iterator iter;
    for (iter=elementIDsSet.constBegin();iter!=elementIDsSet.constEnd();++iter)
    {
        elementsToRemove.push_back(*iter);
    }

    this->removeElements(elementsToRemove,false);

    return (elementsToRemove.size() > 0);
} /* RModel::boolIntersection */


bool RModel::boolUnion(uint nIterations, QList<uint> surfaceEntityIDs)
{
    // Backup arrays
    std::vector<RNode> nodesBkp(this->nodes);
    std::vector<RElement> elementsBkp(this->elements);
    std::vector<RSurface> surfacesBkp;
    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        surfacesBkp.push_back(this->getSurface(surfaceEntityIDs[i]));
    }

    // Break intersected elemements
    try
    {
        uint nIntersected = this->breakIntersectedElements(nIterations,this->findElementIDs(R_ENTITY_GROUP_SURFACE,std::vector<uint>(surfaceEntityIDs.begin(),surfaceEntityIDs.end())));
        if (nIntersected == 0)
        {
            RLogger::info("No intersections were found\n.");
        }
    }
    catch (const RError &error)
    {
        throw RError(RError::Type::Application,R_ERROR_REF,"Failed to break intersected elements. %s", error.getMessage().toUtf8().constData());
    }

    // Remove elements
    QList<uint> elementIDsSet;
    for (int i=0;i<surfaceEntityIDs.size();i++)
    {
        for (int j=0;j<surfaceEntityIDs.size();j++)
        {
            if (i == j)
            {
                continue;
            }
            const RSurface &rSurface = this->getSurface(surfaceEntityIDs[j]);

            std::vector<RR3Vector> elementCenters;
            elementCenters.resize(rSurface.size());

            for (uint k=0;k<rSurface.size();k++)
            {
                this->getElement(rSurface.get(k)).findCenter(this->nodes,elementCenters[k][0],elementCenters[k][1],elementCenters[k][2]);
            }

            std::vector<bool> insideBook;
            try
            {
                insideBook = surfacesBkp[uint(i)].pointsInside(nodesBkp,elementsBkp,elementCenters,false);
            }
            catch (const RError &error)
            {
                throw RError(RError::Type::Application,R_ERROR_REF,"Failed to check if element centers are inside surface. %s",
                             error.getMessage().toUtf8().constData());
            }

            for (uint k=0;k<rSurface.size();k++)
            {
                if (insideBook[k])
                {
                    elementIDsSet.append(rSurface.get(k));
                }
            }
        }
    }

    QList<uint> elementsToRemove;
    elementsToRemove.reserve(int(elementIDsSet.size()));

    QList<uint>::const_iterator iter;
    for (iter=elementIDsSet.constBegin();iter!=elementIDsSet.constEnd();++iter)
    {
        elementsToRemove.push_back(*iter);
    }

    this->removeElements(elementsToRemove,false);

    return (elementsToRemove.size() > 0);
} /* RModel::boolUnion */


uint RModel::coarsenSurfaceElements(const std::vector<uint> &surfaceIDs, double edgeLength, double elementArea, uint *nRemaining)
{
    RLogger::info("Coarsening surface elements\n");
    RLogger::indent();
    QScopeGuard indentGuard([]{ RLogger::unindent(); });

    if (nRemaining)
    {
        *nRemaining = 0;
    }
    if (edgeLength <= 0.0 && elementArea <= 0.0)
    {
        return 0;
    }

    std::vector<uint> elementSurfaces;
    std::vector<RSurfaceReconstructor::Triangle> triangles;
    std::vector<bool> lockedNodes;
    std::vector<std::pair<uint,uint>> lockedEdges;
    this->findSurfaceTriangles(surfaceIDs,false,elementSurfaces,triangles,lockedNodes,lockedEdges);

    RSurfaceRemesher::Options options;
    options.maxDeviation = 0.5 * std::max(edgeLength,std::sqrt(4.0 * std::max(elementArea,0.0) / std::sqrt(3.0)));
    RSurfaceRemesher remesher(this->nodes,triangles,lockedNodes,lockedEdges,options);
    RSurfaceRemesher::Statistics statistics;
    const std::vector<RSurfaceRemesher::Triangle> newTriangles = remesher.coarsen(edgeLength,elementArea,statistics);
    if (nRemaining)
    {
        *nRemaining = statistics.nRemaining;
    }
    if (newTriangles.size() < triangles.size())
    {
        this->replaceSurfaceTriangles(elementSurfaces,remesher.getMovedNodes(),remesher.getNewNodes(),newTriangles);
    }
    return uint(triangles.size() - newTriangles.size());
} /* RModel::coarsenSurfaceElements */


uint RModel::tetrahedralizeSurface(const std::vector<uint> surfaceIDs)
{
    // Remove all volume elements
    while (this->getNVolumes() > 0)
    {
        this->removeVolume(0);
    }
    this->purgeUnusedElements();

    // Create combined surface.
    RSurface surface;

    uint nElements = 0;
    for (uint i=0;i<surfaceIDs.size();i++)
    {
        nElements += this->getSurface(surfaceIDs[i]).size();
    }

    surface.resize(nElements);

    nElements = 0;
    for (uint i=0;i<surfaceIDs.size();i++)
    {
        const RSurface &rSurface = this->getSurface(surfaceIDs[i]);
        for (uint j=0;j<rSurface.size();j++)
        {
            surface.set(nElements++,rSurface.get(j));
        }
    }

    // Generate tetrahedrons.
    std::vector<RNode> steinerNodes;
    std::vector<RElement> volumeElements;
    try
    {
        surface.tetrahedralize(this->getNodes(),this->getElements(),steinerNodes,volumeElements);
    }
    catch (const RError &error)
    {
        RLogger::unindent();
        throw RError(RError::Type::Application,R_ERROR_REF,"Failed to tetrahedralize surface. %s", error.getMessage().toUtf8().constData());
    }

    // Add steiner nodes.
    uint nNodes = uint(this->nodes.size());
    this->nodes.resize(this->nodes.size() + steinerNodes.size());
    for (uint i=0;i<steinerNodes.size();i++)
    {
        this->nodes[nNodes + i] = steinerNodes[i];
    }

    // Add tetrahedrons to volume.
    for (uint i=0;i<volumeElements.size();i++)
    {
        this->addElement(volumeElements[i],true,0);
    }

    return uint(volumeElements.size());
} /* RModel::tetrahedralizeSurface */


void RModel::findSurfaceTriangles(const std::vector<uint> &surfaceIDs,
                                  bool allowVolumes,
                                  std::vector<uint> &elementSurfaces,
                                  std::vector<RSurfaceReconstructor::Triangle> &triangles,
                                  std::vector<bool> &lockedNodes,
                                  std::vector<std::pair<uint,uint>> &lockedEdges) const
{
    // Select linear triangles of given surfaces.
    elementSurfaces.assign(this->getNElements(),RConstants::eod);
    uint nSkipped = 0;
    for (uint surfaceID : surfaceIDs)
    {
        if (surfaceID >= this->getNSurfaces())
        {
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Surface ID %u is out of range (%u surfaces).",surfaceID,this->getNSurfaces());
        }
        const RSurface &rSurface = this->getSurface(surfaceID);
        for (uint j=0;j<rSurface.size();j++)
        {
            uint elementID = rSurface.get(j);
            if (this->getElement(elementID).getType() != R_ELEMENT_TRI1)
            {
                nSkipped++;
                continue;
            }
            if (elementSurfaces[elementID] == RConstants::eod)
            {
                elementSurfaces[elementID] = surfaceID;
            }
        }
    }
    if (nSkipped > 0)
    {
        RLogger::warning("%u non-linear-triangle elements were skipped and will be preserved.\n",nSkipped);
    }

    std::vector<bool> selectedNodes(this->getNNodes(),false);
    triangles.clear();
    for (uint i=0;i<this->getNElements();i++)
    {
        if (elementSurfaces[i] == RConstants::eod)
        {
            continue;
        }
        const RElement &rElement = this->getElement(i);
        RSurfaceReconstructor::Triangle triangle;
        for (uint j=0;j<3;j++)
        {
            triangle.nodes[j] = rElement.getNodeId(j);
            selectedNodes[triangle.nodes[j]] = true;
        }
        triangle.surfaceID = elementSurfaces[i];
        triangles.push_back(triangle);
    }

    // Lock nodes and edges shared with other elements.
    lockedNodes.assign(this->getNNodes(),false);
    lockedEdges.clear();
    for (uint i=0;i<this->getNElements();i++)
    {
        if (elementSurfaces[i] != RConstants::eod)
        {
            continue;
        }
        const RElement &rElement = this->getElement(i);
        bool isAttached = false;
        for (uint j=0;j<rElement.size() && !isAttached;j++)
        {
            isAttached = selectedNodes[rElement.getNodeId(j)];
        }
        if (!isAttached)
        {
            continue;
        }
        if (!allowVolumes && R_ELEMENT_TYPE_IS_VOLUME(rElement.getType()))
        {
            throw RError(RError::Type::InvalidInput,R_ERROR_REF,"Selected surfaces are attached to volume elements. Remove volume mesh before changing surfaces.");
        }
        for (uint j=0;j<rElement.size();j++)
        {
            lockedNodes[rElement.getNodeId(j)] = true;
        }
        uint nCorners = RElement::getNCornerNodes(rElement.getType());
        if (nCorners == 2)
        {
            lockedEdges.push_back({rElement.getNodeId(0),rElement.getNodeId(1)});
        }
        else if (nCorners > 2)
        {
            for (uint j=0;j<nCorners;j++)
            {
                lockedEdges.push_back({rElement.getNodeId(j),rElement.getNodeId((j+1)%nCorners)});
            }
        }
    }
} /* RModel::findSurfaceTriangles */


void RModel::replaceSurfaceTriangles(const std::vector<uint> &elementSurfaces,
                                     const std::vector<std::pair<uint,RNode>> &movedNodes,
                                     const std::vector<RNode> &newNodes,
                                     const std::vector<RSurfaceReconstructor::Triangle> &newTriangles)
{
    // Replace selected triangles.
    std::vector<uint> elementBook(this->getNElements(),0);
    for (uint i=0;i<this->getNElements();i++)
    {
        if (elementSurfaces[i] != RConstants::eod)
        {
            elementBook[i] = RConstants::eod;
        }
    }
    this->removeElementsByBook(elementBook);

    for (const std::pair<uint,RNode> &rMoved : movedNodes)
    {
        this->setNode(rMoved.first,rMoved.second);
    }

    // New nodes follow existing nodes.
    for (const RNode &rNode : newNodes)
    {
        this->addNode(rNode);
    }

    for (const RSurfaceReconstructor::Triangle &triangle : newTriangles)
    {
        RElement element(R_ELEMENT_TRI1);
        for (uint j=0;j<3;j++)
        {
            element.setNodeId(j,triangle.nodes[j]);
        }
        this->addElement(element,true,triangle.surfaceID);
    }

    this->purgeUnusedNodes();

    // Element connectivity has changed.
    this->clearSurfaceNeighbors();
    this->clearVolumeNeighbors();
} /* RModel::replaceSurfaceTriangles */


RSurfaceReconstructor::Statistics RModel::reconstructSurfaces(const std::vector<uint> &surfaceIDs, const RSurfaceReconstructor::Options &options)
{
    RLogger::info("Reconstructing surfaces\n");
    RLogger::indent();
    QScopeGuard indentGuard([]{ RLogger::unindent(); });

    std::vector<uint> elementSurfaces;
    std::vector<RSurfaceReconstructor::Triangle> triangles;
    std::vector<bool> lockedNodes;
    std::vector<std::pair<uint,uint>> lockedEdges;
    this->findSurfaceTriangles(surfaceIDs,false,elementSurfaces,triangles,lockedNodes,lockedEdges);

    RSurfaceReconstructor reconstructor(this->nodes,triangles,lockedNodes,lockedEdges,options);
    RSurfaceReconstructor::Statistics statistics;
    const std::vector<RSurfaceReconstructor::Triangle> newTriangles = reconstructor.reconstruct(statistics);
    this->replaceSurfaceTriangles(elementSurfaces,{},reconstructor.getNewNodes(),newTriangles);

    for (uint surfaceID : surfaceIDs)
    {
        if (this->getSurface(surfaceID).size() == 0)
        {
            RLogger::warning("Surface %u is empty after reconstruction.\n",surfaceID);
        }
    }

    return statistics;
} /* RModel::reconstructSurfaces */


RSurfaceRemesher::Statistics RModel::remeshSurfaces(const std::vector<uint> &surfaceIDs, const RSurfaceRemesher::Options &options)
{
    RLogger::info("Remeshing surfaces\n");
    RLogger::indent();
    QScopeGuard indentGuard([]{ RLogger::unindent(); });

    std::vector<uint> elementSurfaces;
    std::vector<RSurfaceReconstructor::Triangle> triangles;
    std::vector<bool> lockedNodes;
    std::vector<std::pair<uint,uint>> lockedEdges;
    this->findSurfaceTriangles(surfaceIDs,false,elementSurfaces,triangles,lockedNodes,lockedEdges);

    RSurfaceRemesher remesher(this->nodes,triangles,lockedNodes,lockedEdges,options);
    RSurfaceRemesher::Statistics statistics;
    const std::vector<RSurfaceRemesher::Triangle> newTriangles = remesher.remesh(statistics);
    this->replaceSurfaceTriangles(elementSurfaces,remesher.getMovedNodes(),remesher.getNewNodes(),newTriangles);

    return statistics;
} /* RModel::remeshSurfaces */


RRVector RModel::generateMeshSizeFunction(const QSet<RVariableType> variableTypes, double minValue, double maxValue, double trimValueRatio) const
{
    if (variableTypes.size() == 0)
    {
        return RRVector();
    }

    RRVector nodeWeights(this->getNNodes(),0.0);

    // Compare spatial changes, including vector direction, rather than magnitudes.
    // Normalize each variable separately so that different units can be combined.
    foreach (RVariableType variableType, variableTypes)
    {
        const uint variablePosition = this->findVariable(variableType);
        if (variablePosition == RConstants::eod)
        {
            continue;
        }
        const RVariable &rVariable = this->getVariable(variablePosition);
        const bool onNodes = rVariable.getApplyType() == R_VARIABLE_APPLY_NODE;
        if ((!onNodes && rVariable.getApplyType() != R_VARIABLE_APPLY_ELEMENT)
            || rVariable.getNValues() != (onNodes ? this->getNNodes() : this->getNElements()))
        {
            continue;
        }

        std::vector<RRVector> components(rVariable.getNVectors());
        double valueScale = 0.0;
        for (uint j=0;j<rVariable.getNVectors();j++)
        {
            if (onNodes)
            {
                components[j] = rVariable.getValues(j);
            }
            else
            {
                components[j].resize(this->getNNodes());
                RBVector explicitFlags(this->getNElements(),false);
                this->convertElementToNodeVector(rVariable.getValues(j),explicitFlags,components[j]);
            }
            for (double value : components[j])
            {
                if (std::isfinite(value))
                {
                    valueScale = std::max(valueScale,std::abs(value));
                }
            }
        }
        if (valueScale == 0.0)
        {
            continue;
        }

        // Compute per-element contributions in parallel, then reduce onto nodes.
        // This avoids a shared critical section for every pair of nodes.
        RRVector elementGradients(this->getNElements(),0.0);
#pragma omp parallel for default(shared)
        for (int64_t i=0;i<int64_t(this->getNElements());i++)
        {
            const RElement &rElement = this->getElement(uint(i));
            double gradient = 0.0;
            for (uint j=0;j<rElement.size();j++)
            {
                const uint nodeId1 = rElement.getNodeId(j);
                for (uint k=j+1;k<rElement.size();k++)
                {
                    const uint nodeId2 = rElement.getNodeId(k);
                    const double distance = this->getNode(nodeId1).getDistance(this->getNode(nodeId2));
                    if (!(distance > 0.0) || !std::isfinite(distance))
                    {
                        continue;
                    }
                    double change = 0.0;
                    for (const RRVector &component : components)
                    {
                        double delta = component[nodeId1]/valueScale - component[nodeId2]/valueScale;
                        // Ignore roundoff around a constant (possibly large) offset.
                        if (std::abs(delta) <= 64.0*DBL_EPSILON)
                        {
                            delta = 0.0;
                        }
                        change = std::hypot(change,delta);
                    }
                    const double pairGradient = change/distance;
                    if (std::isfinite(pairGradient))
                    {
                        gradient = std::max(gradient,pairGradient);
                    }
                }
            }
            elementGradients[uint(i)] = gradient;
        }

        const double maxGradient = elementGradients.empty() ? 0.0 : RStatistics::findMaximumValue(elementGradients);
        if (!(maxGradient > 0.0))
        {
            continue;
        }
        const double trim = std::isfinite(trimValueRatio) ? std::clamp(trimValueRatio,0.0,1.0-DBL_EPSILON) : 0.0;
        const double saturationGradient = (1.0-trim)*maxGradient;
        for (uint i=0;i<this->getNElements();i++)
        {
            // Changes below 0.1% of the strongest spatial gradient stay coarse.
            const double weight = elementGradients[i] <= 1e-3*maxGradient ? 0.0
                                : std::min(1.0,elementGradients[i]/saturationGradient);
            const RElement &rElement = this->getElement(i);
            for (uint j=0;j<rElement.size();j++)
            {
                const uint nodeID = rElement.getNodeId(j);
                nodeWeights[nodeID] = std::max(nodeWeights[nodeID],weight);
            }
        }
    }

    // Keep zero gradient anchored at the coarsest size, including constant fields.
    RRVector meshSizes(this->getNNodes(),maxValue);
#pragma omp parallel for default(shared)
    for (int64_t i=0;i<int64_t(this->getNNodes());i++)
    {
        meshSizes[uint(i)] = maxValue - nodeWeights[uint(i)]*(maxValue-minValue);
    }

    return meshSizes;
} /* RModel::generateMeshSizeFunction */


uint RModel::findElementOrder(void) const
{
    for (const RElement &rElement : this->elements)
    {
        if (RElement::getOrder(rElement.getType()) == 2)
        {
            return 2;
        }
    }
    return 1;
} /* RModel::findElementOrder */


RUVector RModel::findCornerNodeBook(uint &nCornerNodes) const
{
    // Nodes which are in the middle of an edge of an element and in a corner of none.
    std::vector<bool> isMidEdgeNode(this->getNNodes(),false);
    for (const RElement &rElement : this->elements)
    {
        for (uint i=RElement::getNCornerNodes(rElement.getType());i<rElement.size();i++)
        {
            isMidEdgeNode[rElement.getNodeId(i)] = true;
        }
    }
    for (const RElement &rElement : this->elements)
    {
        const uint nc = std::min(rElement.size(),RElement::getNCornerNodes(rElement.getType()));
        for (uint i=0;i<nc;i++)
        {
            isMidEdgeNode[rElement.getNodeId(i)] = false;
        }
    }

    RUVector nodeBook(this->getNNodes());
    nCornerNodes = 0;
    for (uint i=0;i<this->getNNodes();i++)
    {
        nodeBook[i] = isMidEdgeNode[i] ? RConstants::eod : nCornerNodes++;
    }
    return nodeBook;
} /* RModel::findCornerNodeBook */


uint RModel::convertToSecondOrder(void)
{
    const uint nOldNodes = this->getNNodes();

    std::unordered_map<uint64_t,uint> edgeNodes;
    auto findEdgeKey = [](uint node1, uint node2) -> uint64_t
    {
        return (uint64_t(std::min(node1,node2)) << 32) | uint64_t(std::max(node1,node2));
    };

    for (uint i=0;i<this->getNElements();i++)
    {
        const RElement &rElement = this->getElement(i);
        const RElementType quadraticType = RElement::getQuadraticType(rElement.getType());
        if (quadraticType == R_ELEMENT_NONE || quadraticType == rElement.getType())
        {
            continue;
        }
        RElement element(quadraticType);
        const uint nc = RElement::getNCornerNodes(quadraticType);
        for (uint j=0;j<nc;j++)
        {
            element.setNodeId(j,rElement.getNodeId(j));
        }
        for (uint j=0;j<RElement::getNMidEdgeNodes(quadraticType);j++)
        {
            uint c1, c2;
            RElement::getMidEdgeNodeCorners(quadraticType,j,c1,c2);
            const uint n1 = element.getNodeId(c1);
            const uint n2 = element.getNodeId(c2);
            auto iter = edgeNodes.find(findEdgeKey(n1,n2));
            if (iter == edgeNodes.end())
            {
                const RNode &a = this->getNode(n1);
                const RNode &b = this->getNode(n2);
                this->addNode(RNode(0.5*(a.getX()+b.getX()),0.5*(a.getY()+b.getY()),0.5*(a.getZ()+b.getZ())));
                iter = edgeNodes.emplace(findEdgeKey(n1,n2),this->getNNodes()-1).first;
            }
            element.setNodeId(nc+j,iter->second);
        }
        // Element keeps its group, its kind does not change.
        this->elements[i] = element;
    }

    this->interpolateMidEdgeNodeValues();

    return this->getNNodes() - nOldNodes;
} /* RModel::convertToSecondOrder */


void RModel::interpolateMidEdgeNodeValues(const std::vector<RVariableType> &variableTypes, const std::vector<bool> *pElementMask)
{
    // Corner nodes of the edge of each node in the middle of one.
    std::vector<std::pair<uint,uint>> edgeCorners(this->getNNodes(),{RConstants::eod,RConstants::eod});
    bool found = false;
    for (uint i=0;i<this->getNElements();i++)
    {
        if (pElementMask && (i >= pElementMask->size() || !(*pElementMask)[i]))
        {
            continue;
        }
        const RElement &rElement = this->elements[i];
        const uint nc = RElement::getNCornerNodes(rElement.getType());
        for (uint j=0;j<RElement::getNMidEdgeNodes(rElement.getType());j++)
        {
            uint c1, c2;
            RElement::getMidEdgeNodeCorners(rElement.getType(),j,c1,c2);
            edgeCorners[rElement.getNodeId(nc+j)] = {rElement.getNodeId(c1),rElement.getNodeId(c2)};
            found = true;
        }
    }
    if (!found)
    {
        return;
    }

    for (uint i=0;i<this->getNVariables();i++)
    {
        RVariable &rVariable = this->getVariable(i);
        if (rVariable.getApplyType() != R_VARIABLE_APPLY_NODE || rVariable.getNValues() != this->getNNodes())
        {
            continue;
        }
        if (!variableTypes.empty() && std::find(variableTypes.begin(),variableTypes.end(),rVariable.getType()) == variableTypes.end())
        {
            continue;
        }
        for (uint j=0;j<this->getNNodes();j++)
        {
            if (edgeCorners[j].first == RConstants::eod)
            {
                continue;
            }
            for (uint k=0;k<rVariable.getNVectors();k++)
            {
                rVariable.setValue(k,j,0.5*(rVariable.getValue(k,edgeCorners[j].first) + rVariable.getValue(k,edgeCorners[j].second)));
            }
        }
    }
} /* RModel::interpolateMidEdgeNodeValues */


void RModel::generatePatchSurface(const std::vector<RPatchInput> &patchInput, RPatchBook &book) const
{
    R_ERROR_ASSERT (patchInput.size() == this->getNSurfaces());

    book.clear();

    RDistanceVector<uint> distanceVector(this->getNElements(),RConstants::eod);
    RLogger::info("Patch surface generation\n");
    RLogger::indent();

    for (uint surfaceID=0;surfaceID<this->getNSurfaces();surfaceID++)
    {
        const RSurface &rSurface = this->getSurface(surfaceID);

        if (rSurface.size() == 0)
        {
            continue;
        }
        if (!patchInput[surfaceID].getEmitter() &&!patchInput[surfaceID].getReceiver())
        {
            continue;
        }

        RLogger::info("Generating patch on surface \'%s\'\n", rSurface.getName().toUtf8().constData());
        RLogger::indent();
        RLogger::info("Max. patch size  = %g [%s]\n",patchInput[surfaceID].getPatchArea(),RVariable::getUnits(R_VARIABLE_PATCH_AREA).toUtf8().constData());
        RLogger::info("Max. patch size  = %u [%s]\n",patchInput[surfaceID].getPatchSize(),RVariable::getUnits(R_VARIABLE_PATCH_SIZE).toUtf8().constData());
        RLogger::info("Separation angle = %g [%s]\n",patchInput[surfaceID].getSeparationAngle(),RVariable::getUnits(R_VARIABLE_SEPARATION_ANGLE).toUtf8().constData());
        RLogger::unindent();

        // Separation angle in radians.
        double separationAngleRad = patchInput[surfaceID].getSeparationAngle() * RConstants::pi / 180.0;

        RProgressPrintToLog(false);
        RProgressInitialize("Patch generation:");

        for (uint i=0;i<rSurface.size();i++)
        {
            uint elementID = rSurface.get(i);

            if (book.findPatchID(elementID) != RConstants::eod)
            {
                continue;
            }
            RProgressPrint(i,rSurface.size());

            const RElement &rElement = this->getElement(elementID);
            double elementArea = 0.0;

            if (!rElement.findArea(this->nodes,elementArea))
            {
                RLogger::unindent(true);
                RProgressFinalize("Failed");
                throw RError(RError::Type::Application,R_ERROR_REF,"Could not calculate element area\n");
            }

            // Build distance map.
            this->generateElementDistanceVector(elementID,patchInput[surfaceID].getPatchSize(),separationAngleRad,distanceVector);

            uint patchID = book.createNewPatch(surfaceID);
            double patchArea = 0.0;
            bool addNextElement = true;

            for (uint j=0;j<patchInput[surfaceID].getPatchSize();j++)
            {
                std::vector<uint> distancePositions = distanceVector.getDistancePositions(j);
                for (uint k=0;k<distancePositions.size();k++)
                {
                    if (!this->getElement(distancePositions[k]).findArea(this->nodes,elementArea))
                    {
                        RLogger::unindent(true);
                        RProgressFinalize("Failed");
                        throw RError(RError::Type::Application,R_ERROR_REF,"Could not calculate element area\n");
                    }
                    if (book.findPatchID(distancePositions[k]) != RConstants::eod)
                    {
                        continue;
                    }
                    patchArea += elementArea;
                    book.registerElementID(patchID,distancePositions[k]);

                    if (patchArea > patchInput[surfaceID].getPatchArea())
                    {
                        addNextElement = false;
                        break;
                    }
                }
                if (!addNextElement)
                {
                    break;
                }
            }
        }
        RProgressFinalize("Done");
    }
    RLogger::unindent(true);
} /* RModel::generatePatchSurface */


void RModel::generatePatchInputVector(std::vector<RPatchInput> &patchInput) const
{
    patchInput.resize(this->getNSurfaces(),RPatchInput());
    std::fill(patchInput.begin(),patchInput.end(),RPatchInput());

    for (uint i=0;i<this->getNSurfaces();i++)
    {
        if (!this->getSurface(i).hasBoundaryCondition(R_BOUNDARY_CONDITION_RADIATION))
        {
            continue;
        }
        const RBoundaryCondition &rBoundaryCondition = this->getSurface(i).getBoundaryCondition(R_BOUNDARY_CONDITION_RADIATION);

        uint bcPosition;
        if ((bcPosition = rBoundaryCondition.findComponentPosition(R_VARIABLE_PATCH_AREA)) != RConstants::eod)
        {
            patchInput[i].setPatchArea(rBoundaryCondition.getComponent(bcPosition).getValue(0));
        }
        if ((bcPosition = rBoundaryCondition.findComponentPosition(R_VARIABLE_PATCH_SIZE)) != RConstants::eod)
        {
            patchInput[i].setPatchSize(uint(std::ceil(rBoundaryCondition.getComponent(bcPosition).getValue(0))));
        }
        if ((bcPosition = rBoundaryCondition.findComponentPosition(R_VARIABLE_SEPARATION_ANGLE)) != RConstants::eod)
        {
            patchInput[i].setSeparationAngle(rBoundaryCondition.getComponent(bcPosition).getValue(0));
        }
        if ((bcPosition = rBoundaryCondition.findComponentPosition(R_VARIABLE_RADIATION_EMITTER)) != RConstants::eod)
        {
            patchInput[i].setEmitter(rBoundaryCondition.getComponent(bcPosition).getValue(0) != 0.0);
        }
        if ((bcPosition = rBoundaryCondition.findComponentPosition(R_VARIABLE_RADIATION_RECEIVER)) != RConstants::eod)
        {
            patchInput[i].setReceiver(rBoundaryCondition.getComponent(bcPosition).getValue(0) != 0.0);
        }
    }
} /* RModel::generatePatchInputVector */


void RModel::findPatchCenter(const RPatch &rPatch, double &cx, double &cy, double &cz) const
{
    const RUVector &rElementIDs = rPatch.getElementIDs();

    cx = cy = cz = 0.0;

    double x,y,z;
    uint ne = uint(rElementIDs.size());
    for (uint i=0;i<ne;i++)
    {
        const RElement &rElement = this->getElement(rElementIDs[i]);
        rElement.findCenter(this->getNodes(),x,y,z);
        cx += x;
        cy += y;
        cz += z;
    }
    if (ne > 0)
    {
        cx /= double(ne);
        cy /= double(ne);
        cz /= double(ne);
    }
} /* RModel::findPatchCenter */


void RModel::findPatchNormal(const RPatch &rPatch, double &nx, double &ny, double &nz) const
{
    const RUVector &rElementIDs = rPatch.getElementIDs();

    nx = ny = nz = 0.0;

    double x,y,z;
    uint ne = uint(rElementIDs.size());
    for (uint i=0;i<ne;i++)
    {
        const RElement &rElement = this->getElement(rElementIDs[i]);
        rElement.findNormal(this->getNodes(),x,y,z);
        nx += x;
        ny += y;
        nz += z;
    }
    if (ne > 0)
    {
        nx /= double(ne);
        ny /= double(ne);
        nz /= double(ne);
    }
    double len = sqrt(nx*nx+ny*ny+nz*nz);
    if (len > 0.0)
    {
        nx /= len;
        ny /= len;
        nz /= len;
    }
} /* RModel::findPatchNormal */


void RModel::findPatchArea(const RPatch &rPatch, double &area) const
{
    const RUVector &rElementIDs = rPatch.getElementIDs();

    area = 0.0;

    double a;
    uint ne = uint(rElementIDs.size());
    for (uint i=0;i<ne;i++)
    {
        const RElement &rElement = this->getElement(rElementIDs[i]);
        rElement.findArea(this->getNodes(),a);
        area += a;
    }
} /* RModel::findPatchArea */


QString RModel::findRecentViewFactorMatrixFile() const
{
    QString viewFactorMatrixFile = this->getProblemSetup().getRadiationSetup().getViewFactorMatrixFile();
    if (!viewFactorMatrixFile.isEmpty())
    {
        viewFactorMatrixFile = RRadiationSetup::findRecentViewFactorMatrixFile(viewFactorMatrixFile, this->getTimeSolver().getCurrentTimeStep());
    }
    return viewFactorMatrixFile;
} /* RModel::findRecentViewFactorMatrixFile */


void RModel::generateViewFactorMatrixHeader(RViewFactorMatrixHeader &viewFactorMatrixHeader) const
{
    viewFactorMatrixHeader.setHemicubeResolution(this->getProblemSetup().getRadiationSetup().getResolution());
    this->generatePatchInputVector(viewFactorMatrixHeader.getPatchInput());
    viewFactorMatrixHeader.setNElements(this->getNElements());
} /* RModel::generateViewFactorMatrixHeade */


QString RModel::writeViewFactorMatrix(const RViewFactorMatrix &viewFactorMatrix, const QString &fileName) const
{
    // Write view-factor matrix to file
    uint currentTimeStep = 0;
    if (this->getTimeSolver().getEnabled())
    {
        currentTimeStep = this->getTimeSolver().getCurrentTimeStep()+1;
    }
    QString newViewFactorMatrixFile = RFileUtils::getFileNameWithTimeStep(fileName,currentTimeStep);
    QString linkViewFactorMatrixFile = RFileUtils::getFileNameWithOutTimeStep(newViewFactorMatrixFile);

    RLogger::info("Writing view-factor matrix to file \'%s\'\n",newViewFactorMatrixFile.toUtf8().constData());
    viewFactorMatrix.write(newViewFactorMatrixFile,linkViewFactorMatrixFile);

    return linkViewFactorMatrixFile;
} /* RModel::writeViewFactorMatrix */


RBoundaryCondition RModel::generateDefaultBoundayCondition(RBoundaryConditionType type, REntityGroupType entityGroupType, uint entityID) const
{
    RBoundaryCondition bc(type);

    if (type == R_BOUNDARY_CONDITION_RADIATION &&entityGroupType == R_ENTITY_GROUP_SURFACE)
    {
        uint cPos;

        // Enable radiation emitter
        if ((cPos= bc.findComponentPosition(R_VARIABLE_RADIATION_EMITTER)) != RConstants::eod)
        {
            bc.getComponent(cPos).add(0,1.0);
        }
        // Enable radiation receiver
        if ((cPos= bc.findComponentPosition(R_VARIABLE_RADIATION_RECEIVER)) != RConstants::eod)
        {
            bc.getComponent(cPos).add(0,1.0);
        }
        // Set patch area
        if ((cPos= bc.findComponentPosition(R_VARIABLE_PATCH_AREA)) != RConstants::eod)
        {
            double surfaceArea = 0.0;
            double elementArea;
            for (uint i=0;i<this->getSurface(entityID).size();i++)
            {
                const RElement &rElement = this->getElement(this->getSurface(entityID).get(i));
                if (rElement.findArea(this->nodes,elementArea))
                {
                    surfaceArea += elementArea;
                }
            }
            bc.getComponent(cPos).add(0,10.0*surfaceArea/double(this->getSurface(entityID).size()));
        }
        // Set patch size
        if ((cPos= bc.findComponentPosition(R_VARIABLE_PATCH_SIZE)) != RConstants::eod)
        {
            bc.getComponent(cPos).add(0,10.0);
        }
        // Set separation angle
        if ((cPos= bc.findComponentPosition(R_VARIABLE_SEPARATION_ANGLE)) != RConstants::eod)
        {
            bc.getComponent(cPos).add(0,45.0);
        }
    }

    return bc;
} /* RModel::generateDefaultBoundayCondition */


QString RModel::generateNextEntityName(REntityGroupType groupType, const QString &suggestedName) const
{
    QString entityName;
    uint cnt = 0;
    switch (groupType)
    {
        case R_ENTITY_GROUP_POINT:
        {
            QString templateName(suggestedName.isEmpty() ? RPoint::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNPoints();i++)
                {
                    if (this->getPoint(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_LINE:
        {
            QString templateName(suggestedName.isEmpty() ? RLine::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNLines();i++)
                {
                    if (this->getLine(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_SURFACE:
        {
            QString templateName(suggestedName.isEmpty() ? RSurface::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNSurfaces();i++)
                {
                    if (this->getSurface(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_VOLUME:
        {
            QString templateName(suggestedName.isEmpty() ? RVolume::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNVolumes();i++)
                {
                    if (this->getVolume(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_VECTOR_FIELD:
        {
            QString templateName(suggestedName.isEmpty() ? RVectorField::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNVectorFields();i++)
                {
                    if (this->getVectorField(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_SCALAR_FIELD:
        {
            QString templateName(suggestedName.isEmpty() ? RScalarField::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNScalarFields();i++)
                {
                    if (this->getScalarField(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_STREAM_LINE:
        {
            QString templateName(suggestedName.isEmpty() ? RStreamLine::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNStreamLines();i++)
                {
                    if (this->getStreamLine(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_CUT:
        {
            QString templateName(suggestedName.isEmpty() ? RCut::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNCuts();i++)
                {
                    if (this->getCut(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        case R_ENTITY_GROUP_ISO:
        {
            QString templateName(suggestedName.isEmpty() ? RIso::defaultName + " " : suggestedName);
            bool nameFound = false;
            do
            {
                entityName = templateName + QString::number(++cnt);
                nameFound = false;
                for (uint i=0;i<this->getNIsos();i++)
                {
                    if (this->getIso(i).getName() == entityName)
                    {
                        nameFound = true;
                        break;
                    }
                }
            } while (nameFound);
            break;
        }
        default:
        {
            break;
        }
    }
    return entityName;
} /* RModel::generateNextEntityName */


void RModel::convertElementToNodeVector(const RRVector &elementValues,
                                        const RBVector &setValues,
                                        RRVector &nodeValues,
                                        bool onlySetValues) const
{
    nodeValues.resize(this->getNNodes(),0.0);

    if (onlySetValues)
    {
        for (uint i=0;i<setValues.size();i++)
        {
            if (setValues[i])
            {
                const RElement &rElement = this->getElement(i);
                for (uint j=0;j<rElement.size();j++)
                {
                    nodeValues[rElement.getNodeId(j)] = 0.0;
                }
            }
        }
    }
    else
    {
        nodeValues.fill(0.0);
    }

    std::vector<double> nodeDistance;
    nodeDistance.resize(this->getNNodes(),0.0);

    if (!onlySetValues)
    {
        // Volume elements.
        for (uint i=0;i<this->getNVolumes();i++)
        {
            const RVolume &rVolume = this->getVolume(i);
            for (uint j=0;j<rVolume.size();j++)
            {
                uint elementID = rVolume.get(j);
                const RElement &element = this->getElement(elementID);
                if (!setValues[elementID])
                {
                    RR3Vector center;
                    element.findCenter(this->nodes,center[0],center[1],center[2]);
                    for (uint j=0;j<element.size();j++)
                    {
                        double d = this->nodes[element.getNodeId(j)].getDistance(RNode(center));
                        d = (d < RConstants::eps) ? 1.0 / RConstants::eps : 1.0 / d;

                        nodeValues[element.getNodeId(j)] += d*elementValues[elementID];
                        nodeDistance[element.getNodeId(j)] += d;
                    }
                }
            }
        }
        // Surface elements.
        for (uint i=0;i<this->getNSurfaces();i++)
        {
            const RSurface &rSurface = this->getSurface(i);
            for (uint j=0;j<rSurface.size();j++)
            {
                uint elementID = rSurface.get(j);
                const RElement &element = this->getElement(elementID);
                if (!setValues[elementID])
                {
                    if (rSurface.getThickness() > 0.0)
                    {
                        RR3Vector center;
                        element.findCenter(this->nodes,center[0],center[1],center[2]);
                        for (uint j=0;j<element.size();j++)
                        {
                            double d = this->nodes[element.getNodeId(j)].getDistance(RNode(center));
                            d = (d < RConstants::eps) ? 1.0 / RConstants::eps : 1.0 / d;

                            nodeValues[element.getNodeId(j)] += d*elementValues[elementID];
                            nodeDistance[element.getNodeId(j)] += d;
                        }
                    }
                }
            }
        }
        // Line elements.
        for (uint i=0;i<this->getNLines();i++)
        {
            const RLine &rLine = this->getLine(i);
            for (uint j=0;j<rLine.size();j++)
            {
                uint elementID = rLine.get(j);
                const RElement &element = this->getElement(elementID);
                if (!setValues[elementID])
                {
                    if (rLine.getCrossArea() > 0.0)
                    {
                        RR3Vector center;
                        element.findCenter(this->nodes,center[0],center[1],center[2]);
                        for (uint j=0;j<element.size();j++)
                        {
                            double d = this->nodes[element.getNodeId(j)].getDistance(RNode(center));
                            d = (d < RConstants::eps) ? 1.0 / RConstants::eps : 1.0 / d;

                            nodeValues[element.getNodeId(j)] += d*elementValues[elementID];
                            nodeDistance[element.getNodeId(j)] += d;
                        }
                    }
                }
            }
        }
        // Point elements.
        for (uint i=0;i<this->getNPoints();i++)
        {
            const RPoint &rPoint = this->getPoint(i);
            for (uint j=0;j<rPoint.size();j++)
            {
                uint elementID = rPoint.get(j);
                const RElement &element = this->getElement(elementID);
                if (!setValues[elementID])
                {
                    if (rPoint.getVolume() > 0.0)
                    {
                        for (uint j=0;j<element.size();j++)
                        {
                            nodeValues[element.getNodeId(j)] += elementValues[elementID] / RConstants::eps;
                            nodeDistance[element.getNodeId(j)] += 1.0 / RConstants::eps;
                        }
                    }
                }
            }
        }
    }

    // Volume elements.
    for (uint i=0;i<this->getNVolumes();i++)
    {
        const RVolume &rVolume = this->getVolume(i);
        for (uint j=0;j<rVolume.size();j++)
        {
            uint elementID = rVolume.get(j);
            const RElement &element = this->getElement(elementID);
            if (setValues[elementID])
            {
                for (uint j=0;j<element.size();j++)
                {
                    nodeValues[element.getNodeId(j)] = elementValues[elementID];
                    nodeDistance[element.getNodeId(j)] = 1.0;
                }
            }
        }
    }
    // Surface elements.
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        const RSurface &rSurface = this->getSurface(i);
        for (uint j=0;j<rSurface.size();j++)
        {
            uint elementID = rSurface.get(j);
            const RElement &element = this->getElement(elementID);
            if (setValues[elementID])
            {
                for (uint j=0;j<element.size();j++)
                {
                    nodeValues[element.getNodeId(j)] = elementValues[elementID];
                    nodeDistance[element.getNodeId(j)] = 1.0;
                }
            }
        }
    }
    // Line elements.
    for (uint i=0;i<this->getNLines();i++)
    {
        const RLine &rLine = this->getLine(i);
        for (uint j=0;j<rLine.size();j++)
        {
            uint elementID = rLine.get(j);
            const RElement &element = this->getElement(elementID);
            if (setValues[elementID])
            {
                for (uint j=0;j<element.size();j++)
                {
                    nodeValues[element.getNodeId(j)] = elementValues[elementID];
                    nodeDistance[element.getNodeId(j)] = 1.0;
                }
            }
        }
    }
    // Point elements.
    for (uint i=0;i<this->getNPoints();i++)
    {
        const RPoint &rPoint = this->getPoint(i);
        for (uint j=0;j<rPoint.size();j++)
        {
            uint elementID = rPoint.get(j);
            const RElement &element = this->getElement(elementID);
            if (setValues[elementID])
            {
                for (uint j=0;j<element.size();j++)
                {
                    nodeValues[element.getNodeId(j)] = elementValues[elementID];
                    nodeDistance[element.getNodeId(j)] = 1.0;
                }
            }
        }
    }

    if (!onlySetValues)
    {
        for (uint i=0;i<this->getNNodes();i++)
        {
            if (nodeDistance[i] == 0.0)
            {
                nodeValues[i] = 0.0;
            }
            else
            {
                nodeValues[i] /= double(nodeDistance[i]);
            }
        }
    }
} /* RModel::convertElementToNodeVector */


RSmoothedVariable RModel::findSmoothedVariable(uint variablePosition) const
{
    const RVariable &rVariable = this->getVariable(variablePosition);
    const uint nElements = this->getNElements();
    const uint nNodes = this->getNNodes();

    RSmoothedVariable smoothed;

    // Corners keep element values until they are averaged.
    smoothed.elementOffsets.resize(nElements+1,0);
    for (uint i=0;i<nElements;i++)
    {
        smoothed.elementOffsets[i+1] = smoothed.elementOffsets[i] + this->getElement(i).size();
    }
    smoothed.values.resize(smoothed.elementOffsets[nElements],0.0);

    for (uint i=0;i<nElements;i++)
    {
        const double value = rVariable.getValue(i);
        std::fill(smoothed.values.begin()+smoothed.elementOffsets[i],smoothed.values.begin()+smoothed.elementOffsets[i+1],value);
        smoothed.elementMinValue = (i == 0) ? value : std::min(smoothed.elementMinValue,value);
        smoothed.elementMaxValue = (i == 0) ? value : std::max(smoothed.elementMaxValue,value);
    }

    // Stress invariants of volume elements are computed from averaged components.
    const RVariableType variableType = rVariable.getType();
    const RVariableType componentTypes[6] = { R_VARIABLE_STRESS_X,  R_VARIABLE_STRESS_Y,  R_VARIABLE_STRESS_Z,
                                              R_VARIABLE_STRESS_YZ, R_VARIABLE_STRESS_XZ, R_VARIABLE_STRESS_XY };
    const RVariable *pComponents[6] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
    bool invariantFromComponents = (variableType == R_VARIABLE_STRESS_VON_MISES
                                    || variableType == R_VARIABLE_STRESS_NORMAL
                                    || variableType == R_VARIABLE_STRESS_SHEAR);
    for (uint i=0;i<6 && invariantFromComponents;i++)
    {
        const uint position = this->findVariable(componentTypes[i]);
        if (position == RConstants::eod
            || this->getVariable(position).getApplyType() != R_VARIABLE_APPLY_ELEMENT
            || this->getVariable(position).getNValues() != nElements)
        {
            invariantFromComponents = false;
        }
        else
        {
            pComponents[i] = &this->getVariable(position);
        }
    }

    // Elements averaged with each other.
    struct SmoothingGroup
    {
        RElementGroup const *pElementGroup = nullptr;
        double size = 0.0;
        std::vector<uint> elementIDs;
    };
    std::vector<SmoothingGroup> volumeGroups;
    std::vector<SmoothingGroup> surfaceGroups;
    std::vector<SmoothingGroup> lineGroups;

    auto addElements = [](std::vector<SmoothingGroup> &groups, const RElementGroup &rElementGroup, double size)
    {
        SmoothingGroup *pGroup = nullptr;
        for (SmoothingGroup &group : groups)
        {
            if (group.size == size && group.pElementGroup->getMaterial().propertiesEqual(rElementGroup.getMaterial()))
            {
                pGroup = &group;
                break;
            }
        }
        if (!pGroup)
        {
            groups.emplace_back();
            pGroup = &groups.back();
            pGroup->pElementGroup = &rElementGroup;
            pGroup->size = size;
        }
        for (uint i=0;i<rElementGroup.size();i++)
        {
            pGroup->elementIDs.push_back(rElementGroup.get(i));
        }
    };

    for (uint i=0;i<this->getNVolumes();i++)
    {
        addElements(volumeGroups,this->getVolume(i),0.0);
    }

    // Elements without own results take values from elements around them.
    std::vector<uint> dependentElementIDs;

    for (uint i=0;i<this->getNSurfaces();i++)
    {
        const RSurface &rSurface = this->getSurface(i);
        if (rSurface.getThickness() > 0.0)
        {
            addElements(surfaceGroups,rSurface,rSurface.getThickness());
        }
        else
        {
            for (uint j=0;j<rSurface.size();j++)
            {
                dependentElementIDs.push_back(rSurface.get(j));
            }
        }
    }
    for (uint i=0;i<this->getNLines();i++)
    {
        const RLine &rLine = this->getLine(i);
        if (rLine.getCrossArea() > 0.0)
        {
            addElements(lineGroups,rLine,rLine.getCrossArea());
        }
        else
        {
            for (uint j=0;j<rLine.size();j++)
            {
                dependentElementIDs.push_back(rLine.get(j));
            }
        }
    }

    // Accumulators are reset only for touched nodes, so that many groups do not cost more than one.
    const uint nComponents = invariantFromComponents ? 6 : 1;
    std::vector<double> nodeSum(size_t(nNodes)*nComponents,0.0);
    std::vector<double> nodeWeight(nNodes,0.0);
    std::vector<double> dependentSum(nNodes,0.0);
    std::vector<double> dependentWeight(nNodes,0.0);
    std::vector<uint> touchedNodeIDs;

    bool firstValue = true;

    auto smoothGroup = [&](const SmoothingGroup &group, bool useComponents)
    {
        for (uint elementID : group.elementIDs)
        {
            const RElement &rElement = this->getElement(elementID);

            RR3Vector center;
            rElement.findCenter(this->nodes,center[0],center[1],center[2]);

            for (uint j=0;j<rElement.size();j++)
            {
                const uint nodeID = rElement.getNodeId(j);

                double d = this->nodes[nodeID].getDistance(RNode(center));
                d = (d < RConstants::eps) ? 1.0 / RConstants::eps : 1.0 / d;

                if (nodeWeight[nodeID] == 0.0)
                {
                    touchedNodeIDs.push_back(nodeID);
                }
                nodeWeight[nodeID] += d;
                if (useComponents)
                {
                    for (uint k=0;k<6;k++)
                    {
                        nodeSum[size_t(nodeID)*6+k] += d*pComponents[k]->getValue(elementID);
                    }
                }
                else
                {
                    nodeSum[size_t(nodeID)*nComponents] += d*rVariable.getValue(elementID);
                }
            }
        }

        auto findNodeValue = [&](uint nodeID)
        {
            if (!useComponents)
            {
                return nodeSum[size_t(nodeID)*nComponents]/nodeWeight[nodeID];
            }
            double q[6];
            for (uint k=0;k<6;k++)
            {
                q[k] = nodeSum[size_t(nodeID)*6+k]/nodeWeight[nodeID];
            }
            // Same definitions as in stress solver.
            const double n2 = std::max(0.0,q[0]*q[0] + q[1]*q[1] + q[2]*q[2] - (q[0]*q[1] + q[1]*q[2] + q[2]*q[0]));
            const double s2 = 3.0*(q[3]*q[3] + q[4]*q[4] + q[5]*q[5]);
            if (variableType == R_VARIABLE_STRESS_NORMAL)
            {
                return std::sqrt(n2);
            }
            if (variableType == R_VARIABLE_STRESS_SHEAR)
            {
                return std::sqrt(s2);
            }
            return std::sqrt(n2 + s2);
        };

        for (uint elementID : group.elementIDs)
        {
            const RElement &rElement = this->getElement(elementID);
            for (uint j=0;j<rElement.size();j++)
            {
                const double value = findNodeValue(rElement.getNodeId(j));
                smoothed.values[smoothed.elementOffsets[elementID]+j] = value;
                smoothed.minValue = firstValue ? value : std::min(smoothed.minValue,value);
                smoothed.maxValue = firstValue ? value : std::max(smoothed.maxValue,value);
                firstValue = false;
            }
        }

        for (uint nodeID : touchedNodeIDs)
        {
            dependentSum[nodeID] += findNodeValue(nodeID)*nodeWeight[nodeID];
            dependentWeight[nodeID] += nodeWeight[nodeID];
            nodeWeight[nodeID] = 0.0;
            for (uint k=0;k<nComponents;k++)
            {
                nodeSum[size_t(nodeID)*nComponents+k] = 0.0;
            }
        }
        touchedNodeIDs.clear();
    };

    for (const SmoothingGroup &group : volumeGroups)
    {
        smoothGroup(group,invariantFromComponents);
    }
    // Stress components of surface and line elements are in local element frames.
    for (const SmoothingGroup &group : surfaceGroups)
    {
        smoothGroup(group,false);
    }
    for (const SmoothingGroup &group : lineGroups)
    {
        smoothGroup(group,false);
    }

    for (uint elementID : dependentElementIDs)
    {
        const RElement &rElement = this->getElement(elementID);
        for (uint j=0;j<rElement.size();j++)
        {
            const uint nodeID = rElement.getNodeId(j);
            if (dependentWeight[nodeID] > 0.0)
            {
                smoothed.values[smoothed.elementOffsets[elementID]+j] = dependentSum[nodeID]/dependentWeight[nodeID];
            }
        }
    }

    if (firstValue)
    {
        smoothed.minValue = smoothed.elementMinValue;
        smoothed.maxValue = smoothed.elementMaxValue;
    }

    return smoothed;
} /* RModel::findSmoothedVariable */


void RModel::convertNodeToElementVector(const RRVector &nodeValues,
                                        RRVector &elementValues) const
{
    elementValues.resize(this->getNElements(),0.0);

    // Point elements.
    for (uint i=0;i<this->getNPoints();i++)
    {
        const RPoint &rPoint = this->getPoint(i);
#pragma omp parallel for default(shared)
        for (int64_t j=0;j<int64_t(rPoint.size());j++)
        {
            if (rPoint.getVolume() <= 0.0)
            {
                continue;
            }
            uint elementID = rPoint.get(uint(j));
            elementValues[elementID] = 0.0;
            const RElement &element = this->getElement(elementID);
            for (uint k=0;k<element.size();k++)
            {
                elementValues[elementID] += nodeValues[element.getNodeId(k)];
            }
            elementValues[elementID] /= element.size();
        }
    }
    // Line elements.
    for (uint i=0;i<this->getNLines();i++)
    {
        const RLine &rLine = this->getLine(i);
#pragma omp parallel for default(shared)
        for (int64_t j=0;j<(rLine.size());j++)
        {
            if (rLine.getCrossArea() <= 0.0)
            {
                continue;
            }
            uint elementID = rLine.get(uint(j));
            elementValues[elementID] = 0.0;
            const RElement &element = this->getElement(elementID);
            for (uint k=0;k<element.size();k++)
            {
                elementValues[elementID] += nodeValues[element.getNodeId(k)];
            }
            elementValues[elementID] /= element.size();
        }
    }
    // Surface elements.
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        const RSurface &rSurface = this->getSurface(i);
#pragma omp parallel for default(shared)
        for (int64_t j=0;j<(rSurface.size());j++)
        {
            if (rSurface.getThickness() <= 0.0)
            {
                continue;
            }
            uint elementID = rSurface.get(uint(j));
            elementValues[elementID] = 0.0;
            const RElement &element = this->getElement(elementID);
            for (uint k=0;k<element.size();k++)
            {
                elementValues[elementID] += nodeValues[element.getNodeId(k)];
            }
            elementValues[elementID] /= element.size();
        }
    }
    // Volume elements.
    for (uint i=0;i<this->getNVolumes();i++)
    {
        const RVolume &rVolume = this->getVolume(i);
#pragma omp parallel for default(shared)
        for (int64_t j=0;j<int64_t(rVolume.size());j++)
        {
            uint elementID = rVolume.get(uint(j));
            elementValues[elementID] = 0.0;
            const RElement &element = this->getElement(elementID);
            for (uint k=0;k<element.size();k++)
            {
                elementValues[elementID] += nodeValues[element.getNodeId(k)];
            }
            elementValues[elementID] /= element.size();
        }
    }
} /* RModel::convertNodeToElementVector */


void RModel::clearBoundaryConditions()
{
    for (uint i=0;i<this->getNPoints();i++)
    {
        this->getPoint(i).removeAllBoundaryConditions();
    }
    for (uint i=0;i<this->getNLines();i++)
    {
        this->getLine(i).removeAllBoundaryConditions();
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        this->getSurface(i).removeAllBoundaryConditions();
    }
    for (uint i=0;i<this->getNVolumes();i++)
    {
        this->getVolume(i).removeAllBoundaryConditions();
    }
} /* RModel::clearBoundaryConditions */


void RModel::clearInitialConditions()
{
    for (uint i=0;i<this->getNPoints();i++)
    {
        this->getPoint(i).removeAllInitialConditions();
    }
    for (uint i=0;i<this->getNLines();i++)
    {
        this->getLine(i).removeAllInitialConditions();
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        this->getSurface(i).removeAllInitialConditions();
    }
    for (uint i=0;i<this->getNVolumes();i++)
    {
        this->getVolume(i).removeAllInitialConditions();
    }
} /* RModel::clearInitialConditions */


void RModel::clearEnvironmentConditions()
{
    for (uint i=0;i<this->getNPoints();i++)
    {
        this->getPoint(i).removeAllEnvironmentConditions();
    }
    for (uint i=0;i<this->getNLines();i++)
    {
        this->getLine(i).removeAllEnvironmentConditions();
    }
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        this->getSurface(i).removeAllEnvironmentConditions();
    }
    for (uint i=0;i<this->getNVolumes();i++)
    {
        this->getVolume(i).removeAllEnvironmentConditions();
    }
} /* RModel::clearEnvironmentConditions */


void RModel::clearEntityVariableData()
{
    for (uint i=0;i<this->getNEntityGroups();i++)
    {
        this->getEntityGroupPtr(i)->getData().getVariableData().clear();
    }
} /* RModel::clearEntityVariableData */


void RModel::clearEntityVariableData(RVariableType variableType)
{
    for (uint i=0;i<this->getNEntityGroups();i++)
    {
        this->getEntityGroupPtr(i)->getData().getVariableData().erase(variableType);
    }
} /* RModel::clearEntityVariableData */


QString RModel::getDefaultFileExtension(bool binary)
{
    if (binary)
    {
        return "rbm";
    }
    else
    {
        return "ram";
    }
} /* RModel::getDefaultFileExtension */


QString RModel::getJsonFileExtension(bool compressed)
{
    return compressed ? "json.gz" : "json";
} /* RModel::getJsonFileExtension */


bool RModel::isJsonFileExtension(const QString &extension)
{
    return extension == RModel::getJsonFileExtension(false) || extension == RModel::getJsonFileExtension(true);
} /* RModel::isJsonFileExtension */


QString RModel::readLinkTarget(const QString &fileName)
{
    const QString ext = RFileUtils::getExtension(fileName);

    if (ext == RModel::getJsonFileExtension())
    {
        // Link file has only one short value, do not parse whole models.
        const qint64 maxLinkFileSize = 65536;

        QFile linkFile(fileName);
        if (linkFile.size() > maxLinkFileSize || !linkFile.open(QIODevice::ReadOnly))
        {
            return QString();
        }
        const QString target = QJsonDocument::fromJson(linkFile.readAll()).object()[jsonLinkKey].toString();
        return target.isEmpty() ? QString() : RFileUtils::findLinkTargetFileName(fileName,target);
    }

    const bool binary = (ext == RModel::getDefaultFileExtension(true));
    if (!binary && ext != RModel::getDefaultFileExtension(false))
    {
        return QString();
    }

    RFile linkFile(fileName,binary ? RFile::BINARY : RFile::ASCII);
    if (!linkFile.open(binary ? QIODevice::ReadOnly : (QIODevice::ReadOnly | QIODevice::Text)))
    {
        return QString();
    }

    RFileHeader fileHeader;
    try
    {
        if (binary)
        {
            RFileIO::readBinary(linkFile,fileHeader);
        }
        else
        {
            RFileIO::readAscii(linkFile,fileHeader);
        }
    }
    catch (const RError &)
    {
        return QString();
    }

    if (fileHeader.getType() != R_FILE_TYPE_LINK)
    {
        return QString();
    }
    return RFileUtils::findLinkTargetFileName(fileName,fileHeader.getInformation());
} /* RModel::readLinkTarget */


QStringList RModel::removeRecords(const QString &fileName, const QStringList &recordFileNames)
{
    const QString modelFileName = RFileUtils::getFileNameWithOutTimeStep(fileName);

    // Record without which the model could not be opened.
    const QString neededFileName = RFileUtils::fileExists(modelFileName) ? RModel::readLinkTarget(modelFileName) : fileName;

    QStringList failedFileNames;

    for (const QString &recordFileName : recordFileNames)
    {
        if (QFileInfo(recordFileName) == QFileInfo(modelFileName))
        {
            // This is the model and not its record.
            continue;
        }

        if (!neededFileName.isEmpty() && QFileInfo(recordFileName) == QFileInfo(neededFileName))
        {
            RLogger::info("Moving file \'%s\' to \'%s\'\n",recordFileName.toUtf8().constData(),modelFileName.toUtf8().constData());

            // Link file is replaced in one step, which QFile::rename() does not do.
            std::error_code errorCode;
            std::filesystem::rename(QFileInfo(recordFileName).filesystemAbsoluteFilePath(),
                                    QFileInfo(modelFileName).filesystemAbsoluteFilePath(),
                                    errorCode);
            if (errorCode)
            {
                failedFileNames.append(recordFileName);
            }
            continue;
        }

        RLogger::info("Removing file \'%s\'\n",recordFileName.toUtf8().constData());

        if (!QFile::remove(recordFileName))
        {
            failedFileNames.append(recordFileName);
        }
    }

    return failedFileNames;
} /* RModel::removeRecords */


RVersion RModel::readFileVersion(const QString &fileName)
{
    // Limit number of followed links to protect against link cycles.
    const uint maxLinks = 32;

    QString targetFileName(fileName);

    for (uint i=0;i<=maxLinks;i++)
    {
        if (targetFileName.isEmpty())
        {
            throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
        }

        QString ext = RFileUtils::getExtension(targetFileName);
        bool binary = true;
        if (ext == RModel::getDefaultFileExtension(false))
        {
            binary = false;
        }
        else if (ext != RModel::getDefaultFileExtension(true))
        {
            throw RError(RError::Type::InvalidFileName,R_ERROR_REF, "Unknown extension \"" + ext + "\".");
        }

        RFile modelFile(targetFileName,binary ? RFile::BINARY : RFile::ASCII);
        if (!modelFile.open(binary ? QIODevice::ReadOnly : (QIODevice::ReadOnly | QIODevice::Text)))
        {
            throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",targetFileName.toUtf8().constData());
        }

        RFileHeader fileHeader;
        if (binary)
        {
            RFileIO::readBinary(modelFile,fileHeader);
        }
        else
        {
            RFileIO::readAscii(modelFile,fileHeader);
        }
        modelFile.close();

        if (fileHeader.getType() == R_FILE_TYPE_LINK)
        {
            targetFileName = RFileUtils::findLinkTargetFileName(targetFileName,fileHeader.getInformation());
            continue;
        }
        if (fileHeader.getType() != R_FILE_TYPE_MODEL)
        {
            throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"File type of the file \'" + targetFileName + "\' is not MODEL.");
        }
        return fileHeader.getVersion();
    }

    throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Too many links when resolving the file \'" + fileName + "\'.");
} /* RModel::readFileVersion */


QString RModel::readAscii(const QString &fileName)
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    RLogger::info("Reading ascii model file \'%s\'\n",fileName.toUtf8().constData());

    RFile modelFile(fileName,RFile::ASCII);

    if (!modelFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",fileName.toUtf8().constData());
    }

    RFileHeader fileHeader;

    RLogger::debug("Reading file header\n");
    RFileIO::readAscii(modelFile,fileHeader);
    RLogger::debug("File header: %s\n",fileHeader.toString().toUtf8().constData());
    if (fileHeader.getType() == R_FILE_TYPE_LINK)
    {
        QString targetFileName(RFileUtils::findLinkTargetFileName(fileName,fileHeader.getInformation()));
        RLogger::info("File \'%s\' is a link file pointing to \'%s\'\n",fileName.toUtf8().constData(),targetFileName.toUtf8().constData());
        return targetFileName;
    }
    if (fileHeader.getType() != R_FILE_TYPE_MODEL)
    {
        throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"File type of the file \'" + fileName + "\' is not MODEL.");
    }

    RLogger::debug("File version: %s (target: %s)\n",
                   fileHeader.getVersion().toString().toUtf8().constData(),
                   RModel::version.toString().toUtf8().constData());

    if (fileHeader.getVersion() > RModel::version)
    {
        RLogger::warning("File '%s' has a newer file format version (%s) than supported (%s). It may not be read correctly.\n",
                         fileName.toUtf8().constData(),
                         fileHeader.getVersion().toString().toUtf8().constData(),
                         RModel::version.toString().toUtf8().constData());
    }

    // Set file version
    modelFile.setVersion(fileHeader.getVersion());

    // Reading mesh/model values

    RFileIO::readAscii(modelFile,this->name);
    RLogger::debug("Name: '%s'\n",this->name.toUtf8().constData());
    RFileIO::readAscii(modelFile,this->description);
    RLogger::debug("Description: '%s'\n",this->description.toUtf8().constData());
    uint nNodes = 0;
    RFileIO::readAscii(modelFile,nNodes);
    RLogger::debug("Nodes: %u\n",nNodes);
    this->nodes.resize(nNodes);
    for (uint i=0;i<nNodes;i++)
    {
        RFileIO::readAscii(modelFile,this->nodes[i]);
    }
    uint nElements = 0;
    RFileIO::readAscii(modelFile,nElements);
    RLogger::debug("Elements: %u\n",nElements);
    this->elements.resize(nElements);
    for (uint i=0;i<nElements;i++)
    {
        RFileIO::readAscii(modelFile,this->elements[i]);
    }
    uint nPoints = 0;
    RFileIO::readAscii(modelFile,nPoints);
    RLogger::debug("Points: %u\n",nPoints);
    this->points.resize(nPoints);
    for (uint i=0;i<nPoints;i++)
    {
        RFileIO::readAscii(modelFile,this->points[i]);
    }
    uint nLines = 0;
    RFileIO::readAscii(modelFile,nLines);
    RLogger::debug("Lines: %u\n",nLines);
    this->lines.resize(nLines);
    for (uint i=0;i<nLines;i++)
    {
        RFileIO::readAscii(modelFile,this->lines[i]);
    }
    uint nSurfaces = 0;
    RFileIO::readAscii(modelFile,nSurfaces);
    RLogger::debug("Surfaces: %u\n",nSurfaces);
    this->surfaces.resize(nSurfaces);
    for (uint i=0;i<nSurfaces;i++)
    {
        RFileIO::readAscii(modelFile,this->surfaces[i]);
    }
    uint nVolumes = 0;
    RFileIO::readAscii(modelFile,nVolumes);
    RLogger::debug("Volumes: %u\n",nVolumes);
    this->volumes.resize(nVolumes);
    for (uint i=0;i<nVolumes;i++)
    {
        RFileIO::readAscii(modelFile,this->volumes[i]);
    }
    uint nVectorFields = 0;
    RFileIO::readAscii(modelFile,nVectorFields);
    RLogger::debug("Vector fields: %u\n",nVectorFields);
    this->vectorFields.resize(nVectorFields);
    for (uint i=0;i<nVectorFields;i++)
    {
        RFileIO::readAscii(modelFile,this->vectorFields[i]);
    }
    uint nScalarFields = 0;
    RFileIO::readAscii(modelFile,nScalarFields);
    RLogger::debug("Scalar fields: %u\n",nScalarFields);
    this->scalarFields.resize(nScalarFields);
    for (uint i=0;i<nScalarFields;i++)
    {
        RFileIO::readAscii(modelFile,this->scalarFields[i]);
    }
    uint nStreamLines = 0;
    RFileIO::readAscii(modelFile,nStreamLines);
    RLogger::debug("Stream lines: %u\n",nStreamLines);
    this->streamLines.resize(nStreamLines);
    for (uint i=0;i<nStreamLines;i++)
    {
        RFileIO::readAscii(modelFile,this->streamLines[i]);
    }
    uint nCuts = 0;
    RFileIO::readAscii(modelFile,nCuts);
    RLogger::debug("Cuts: %u\n",nCuts);
    this->cuts.resize(nCuts);
    for (uint i=0;i<nCuts;i++)
    {
        RFileIO::readAscii(modelFile,this->cuts[i]);
    }
    uint nIsos = 0;
    RFileIO::readAscii(modelFile,nIsos);
    RLogger::debug("ISOs: %u\n",nIsos);
    this->isos.resize(nIsos);
    for (uint i=0;i<nIsos;i++)
    {
        RFileIO::readAscii(modelFile,this->isos[i]);
    }
    RFileIO::readAscii(modelFile,this->modelData);

    // Reading problem values

    RFileIO::readAscii(modelFile,this->taskTree);
    RLogger::debug("Task tree ...\n");
    RFileIO::readAscii(modelFile,this->timeSolver);
    RLogger::debug("Time solver ...\n");
    RFileIO::readAscii(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::CG));
    RLogger::debug("Matrix solver configuration (CG) ...\n");
    if (modelFile.getVersion() > RVersion(0,3,2))
    {
        RFileIO::readAscii(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::GMRES));
        RLogger::debug("Matrix solver configuration (GMRES) ...\n");
    }
    RFileIO::readAscii(modelFile,this->monitoringPointManager);
    RLogger::debug("Monitoring points manager ...\n");
    RFileIO::readAscii(modelFile,this->problemSetup);
    RLogger::debug("Problem setup: %s\n",problemSetup.toString().toUtf8().constData());

    // Reading results values

    RFileIO::readAscii(modelFile,this->RResults::nnodes);
    RLogger::debug("Results nodes: %u\n",this->RResults::nnodes);
    RFileIO::readAscii(modelFile,this->RResults::nelements);
    RLogger::debug("Results elements: %u\n",this->RResults::nelements);
    uint nVariables = 0;
    RFileIO::readAscii(modelFile,nVariables);
    RLogger::debug("variables: %u\n",nVariables);
    this->RResults::variables.resize(nVariables);
    for (uint i=0;i<this->RResults::variables.size();i++)
    {
        RFileIO::readAscii(modelFile,this->RResults::variables[i]);
    }

    // Reading neighbor information.
    uint nSurfaceNeigs = 0;
    RFileIO::readAscii(modelFile,nSurfaceNeigs);
    RLogger::debug("Surface neighbors: %u\n",nSurfaceNeigs);
    this->surfaceNeigs.resize(nSurfaceNeigs);
    for (uint i=0;i<this->surfaceNeigs.size();i++)
    {
        RFileIO::readAscii(modelFile,this->surfaceNeigs[i]);
    }
    uint nVolumeNeigs = 0;
    RFileIO::readAscii(modelFile,nVolumeNeigs);
    RLogger::debug("Volume neighbors: %u\n",nVolumeNeigs);
    this->volumeNeigs.resize(nVolumeNeigs);
    for (uint i=0;i<this->volumeNeigs.size();i++)
    {
        RFileIO::readAscii(modelFile,this->volumeNeigs[i]);
    }

    // Reading support reactions. They were added at the end of file version
    // 1.5.0 later on, so files saved before end with the neighbor information.
    this->RResults::clearSupportReactions();
    modelFile.getTextStream().skipWhiteSpace();
    if (!modelFile.getTextStream().atEnd())
    {
        uint nSupportReactions = 0;
        RFileIO::readAscii(modelFile,nSupportReactions);
        RLogger::debug("Support reactions: %u\n",nSupportReactions);
        std::vector<RSupportReaction> supportReactions(nSupportReactions);
        for (uint i=0;i<nSupportReactions;i++)
        {
            RFileIO::readAscii(modelFile,supportReactions[i]);
        }
        RR3Vector appliedLoad;
        RFileIO::readAscii(modelFile,appliedLoad);
        this->RResults::setSupportReactions(supportReactions,appliedLoad);
    }

    modelFile.close();

    return QString();
} /* RModel::readAscii */


QString RModel::readBinary(const QString &fileName)
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    RLogger::info("Reading binary model file \'%s\'\n",fileName.toUtf8().constData());

    RFile modelFile(fileName,RFile::BINARY);

    if (!modelFile.open(QIODevice::ReadOnly))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",fileName.toUtf8().constData());
    }

    RFileHeader fileHeader;

    RLogger::debug("Reading file header\n");
    RFileIO::readBinary(modelFile,fileHeader);
    RLogger::debug("File header: %s\n",fileHeader.toString().toUtf8().constData());
    if (fileHeader.getType() == R_FILE_TYPE_LINK)
    {
        QString targetFileName(RFileUtils::findLinkTargetFileName(fileName,fileHeader.getInformation()));
        RLogger::info("File \'%s\' is a link file pointing to \'%s\'\n",fileName.toUtf8().constData(),targetFileName.toUtf8().constData());
        return targetFileName;
    }
    if (fileHeader.getType() != R_FILE_TYPE_MODEL)
    {
        throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"File type of the file \'" + fileName + "\' is not MODEL.");
    }

    RLogger::debug("File version: %s (target: %s)\n",
                   fileHeader.getVersion().toString().toUtf8().constData(),
                   RModel::version.toString().toUtf8().constData());

    if (fileHeader.getVersion() > RModel::version)
    {
        RLogger::warning("File '%s' has a newer file format version (%s) than supported (%s). It may not be read correctly.\n",
                         fileName.toUtf8().constData(),
                         fileHeader.getVersion().toString().toUtf8().constData(),
                         RModel::version.toString().toUtf8().constData());
    }

    // Set file version
    modelFile.setVersion(fileHeader.getVersion());

    // Reading mesh/model values

    RFileIO::readBinary(modelFile,this->name);
    RLogger::debug("Name: '%s'\n",this->name.toUtf8().constData());
    RFileIO::readBinary(modelFile,this->description);
    RLogger::debug("Description: '%s'\n",this->description.toUtf8().constData());
    uint nNodes = 0;
    RFileIO::readBinary(modelFile,nNodes);
    RLogger::debug("Nodes: %u\n",nNodes);
    this->nodes.resize(nNodes);
    for (uint i=0;i<nNodes;i++)
    {
        RFileIO::readBinary(modelFile,this->nodes[i]);
    }
    uint nElements = 0;
    RFileIO::readBinary(modelFile,nElements);
    RLogger::debug("Elements: %u\n",nElements);
    this->elements.resize(nElements);
    for (uint i=0;i<nElements;i++)
    {
        RFileIO::readBinary(modelFile,this->elements[i]);
    }
    uint nPoints = 0;
    RFileIO::readBinary(modelFile,nPoints);
    RLogger::debug("Points: %u\n",nPoints);
    this->points.resize(nPoints);
    for (uint i=0;i<nPoints;i++)
    {
        RFileIO::readBinary(modelFile,this->points[i]);
    }
    uint nLines = 0;
    RFileIO::readBinary(modelFile,nLines);
    RLogger::debug("Lines: %u\n",nLines);
    this->lines.resize(nLines);
    for (uint i=0;i<nLines;i++)
    {
        RFileIO::readBinary(modelFile,this->lines[i]);
    }
    uint nSurfaces = 0;
    RFileIO::readBinary(modelFile,nSurfaces);
    RLogger::debug("Surfaces: %u\n",nSurfaces);
    this->surfaces.resize(nSurfaces);
    for (uint i=0;i<nSurfaces;i++)
    {
        RFileIO::readBinary(modelFile,this->surfaces[i]);
    }
    uint nVolumes = 0;
    RFileIO::readBinary(modelFile,nVolumes);
    RLogger::debug("Volumes: %u\n",nVolumes);
    this->volumes.resize(nVolumes);
    for (uint i=0;i<nVolumes;i++)
    {
        RFileIO::readBinary(modelFile,this->volumes[i]);
    }
    uint nVectorFields = 0;
    RFileIO::readBinary(modelFile,nVectorFields);
    RLogger::debug("Vector fields: %u\n",nVectorFields);
    this->vectorFields.resize(nVectorFields);
    for (uint i=0;i<nVectorFields;i++)
    {
        RFileIO::readBinary(modelFile,this->vectorFields[i]);
    }
    uint nScalarFields = 0;
    RFileIO::readBinary(modelFile,nScalarFields);
    RLogger::debug("Scalar fields: %u\n",nScalarFields);
    this->scalarFields.resize(nScalarFields);
    for (uint i=0;i<nScalarFields;i++)
    {
        RFileIO::readBinary(modelFile,this->scalarFields[i]);
    }
    uint nStreamLines = 0;
    RFileIO::readBinary(modelFile,nStreamLines);
    RLogger::debug("Stream lines: %u\n",nStreamLines);
    this->streamLines.resize(nStreamLines);
    for (uint i=0;i<nStreamLines;i++)
    {
        RFileIO::readBinary(modelFile,this->streamLines[i]);
    }
    uint nCuts = 0;
    RFileIO::readBinary(modelFile,nCuts);
    RLogger::debug("Cuts: %u\n",nCuts);
    this->cuts.resize(nCuts);
    for (uint i=0;i<nCuts;i++)
    {
        RFileIO::readBinary(modelFile,this->cuts[i]);
    }
    uint nIsos = 0;
    RFileIO::readBinary(modelFile,nIsos);
    RLogger::debug("ISOs: %u\n",nIsos);
    this->isos.resize(nIsos);
    for (uint i=0;i<nIsos;i++)
    {
        RFileIO::readBinary(modelFile,this->isos[i]);
    }
    RFileIO::readBinary(modelFile,this->modelData);

    // Reading problem values

    RFileIO::readBinary(modelFile,this->taskTree);
    RLogger::debug("Task tree ...\n");
    RFileIO::readBinary(modelFile,this->timeSolver);
    RLogger::debug("Time solver ...\n");
    RFileIO::readBinary(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::CG));
    RLogger::debug("Matrix solver configuration (CG) ...\n");
    if (modelFile.getVersion() > RVersion(0,3,2))
    {
        RFileIO::readBinary(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::GMRES));
        RLogger::debug("Matrix solver configuration (GMRES) ...\n");
    }
    RFileIO::readBinary(modelFile,this->monitoringPointManager);
    RLogger::debug("Monitoring points manager ...\n");
    RFileIO::readBinary(modelFile,this->problemSetup);
    RLogger::debug("Problem setup: %s\n",problemSetup.toString().toUtf8().constData());

    // Reading results values

    RFileIO::readBinary(modelFile,this->RResults::nnodes);
    RLogger::debug("Results nodes: %u\n",this->RResults::nnodes);
    RFileIO::readBinary(modelFile,this->RResults::nelements);
    RLogger::debug("Results elements: %u\n",this->RResults::nelements);
    uint nVariables = 0;
    RFileIO::readBinary(modelFile,nVariables);
    RLogger::debug("variables: %u\n",nVariables);
    this->RResults::variables.resize(nVariables);
    for (uint i=0;i<this->RResults::variables.size();i++)
    {
        RFileIO::readBinary(modelFile,this->RResults::variables[i]);
    }

    // Reading neighbor information.
    uint nSurfaceNeigs = 0;
    RFileIO::readBinary(modelFile,nSurfaceNeigs);
    RLogger::debug("Surface neighbors: %u\n",nSurfaceNeigs);
    this->surfaceNeigs.resize(nSurfaceNeigs);
    for (uint i=0;i<this->surfaceNeigs.size();i++)
    {
        RFileIO::readBinary(modelFile,this->surfaceNeigs[i]);
    }
    uint nVolumeNeigs = 0;
    RFileIO::readBinary(modelFile,nVolumeNeigs);
    RLogger::debug("Volume neighbors: %u\n",nVolumeNeigs);
    this->volumeNeigs.resize(nVolumeNeigs);
    for (uint i=0;i<this->volumeNeigs.size();i++)
    {
        RFileIO::readBinary(modelFile,this->volumeNeigs[i]);
    }

    // Reading support reactions. They were added at the end of file version
    // 1.5.0 later on, so files saved before end with the neighbor information.
    this->RResults::clearSupportReactions();
    if (!modelFile.atEnd())
    {
        uint nSupportReactions = 0;
        RFileIO::readBinary(modelFile,nSupportReactions);
        RLogger::debug("Support reactions: %u\n",nSupportReactions);
        std::vector<RSupportReaction> supportReactions(nSupportReactions);
        for (uint i=0;i<nSupportReactions;i++)
        {
            RFileIO::readBinary(modelFile,supportReactions[i]);
        }
        RR3Vector appliedLoad;
        RFileIO::readBinary(modelFile,appliedLoad);
        this->RResults::setSupportReactions(supportReactions,appliedLoad);
    }

    modelFile.close();

    return QString();
} /* RModel::readBinary */


void RModel::writeAscii(const QString &fileName) const
{
    RProgressInitialize("Writing model file");

    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    RLogger::info("Writing ascii model file \'%s\'\n",fileName.toUtf8().constData());

    RSaveFile modelFile(fileName,RSaveFile::ASCII);

    if (!modelFile.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",fileName.toUtf8().constData());
    }

    uint64_t nsteps = this->getNNodes()
                    + this->getNElements()
                    + this->getNPoints()
                    + this->getNLines()
                    + this->getNSurfaces()
                    + this->getNVolumes()
                    + this->getNVectorFields()
                    + this->getNScalarFields()
                    + this->getNStreamLines()
                    + this->getNCuts()
                    + this->getNIsos();
    uint64_t cstep = 0;

    RFileHeader fileHeader(R_FILE_TYPE_MODEL,RModel::version);
    RLogger::debug("File header: %s\n",fileHeader.toString().toUtf8().constData());
    RFileIO::writeAscii(modelFile,fileHeader);

    // Writing mesh/model values

    RLogger::debug("Name: '%s'\n",this->name.toUtf8().constData());
    RFileIO::writeAscii(modelFile,RFileIO::toQuotedString(this->name));
    RLogger::debug("Description: '%s'\n",this->description.toUtf8().constData());
    RFileIO::writeAscii(modelFile,RFileIO::toQuotedString(this->description));
    RLogger::debug("Nodes: %u\n",this->getNNodes());
    RFileIO::writeAscii(modelFile,this->getNNodes());
    for (uint i=0;i<this->getNNodes();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->nodes[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Elements: %u\n",this->getNElements());
    RFileIO::writeAscii(modelFile,this->getNElements());
    for (uint i=0;i<this->getNElements();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->elements[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Points: %u\n",this->getNPoints());
    RFileIO::writeAscii(modelFile,this->getNPoints());
    for (uint i=0;i<this->getNPoints();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->points[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Lines: %u\n",this->getNLines());
    RFileIO::writeAscii(modelFile,this->getNLines());
    for (uint i=0;i<this->getNLines();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->lines[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Surfaces: %u\n",this->getNSurfaces());
    RFileIO::writeAscii(modelFile,this->getNSurfaces());
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->surfaces[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Volumes: %u\n",this->getNVolumes());
    RFileIO::writeAscii(modelFile,this->getNVolumes());
    for (uint i=0;i<this->getNVolumes();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->volumes[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Vector fields: %u\n",this->getNVectorFields());
    RFileIO::writeAscii(modelFile,this->getNVectorFields());
    for (uint i=0;i<this->getNVectorFields();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->vectorFields[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Scalar fields: %u\n",this->getNScalarFields());
    RFileIO::writeAscii(modelFile,this->getNScalarFields());
    for (uint i=0;i<this->getNScalarFields();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->scalarFields[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Stream lines: %u\n",this->getNStreamLines());
    RFileIO::writeAscii(modelFile,this->getNStreamLines());
    for (uint i=0;i<this->getNStreamLines();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->streamLines[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("Cuts: %u\n",this->getNCuts());
    RFileIO::writeAscii(modelFile,this->getNCuts());
    for (uint i=0;i<this->getNCuts();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->cuts[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RLogger::debug("ISOs: %u\n",this->getNIsos());
    RFileIO::writeAscii(modelFile,this->getNIsos());
    for (uint i=0;i<this->getNIsos();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeAscii(modelFile,this->isos[i],false);
        RFileIO::writeNewLineAscii(modelFile);
    }
    RFileIO::writeAscii(modelFile,this->modelData);

    // Writing problem values

    RLogger::debug("Task tree ...\n");
    RFileIO::writeAscii(modelFile,this->taskTree);
    RLogger::debug("Time solver ...\n");
    RFileIO::writeAscii(modelFile,this->timeSolver);
    RLogger::debug("Matrix solver configuration (CG) ...\n");
    RFileIO::writeAscii(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::CG));
    RLogger::debug("Matrix solver configuration (GMRES) ...\n");
    RFileIO::writeAscii(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::GMRES));
    RLogger::debug("Monitoring points manager ...\n");
    RFileIO::writeAscii(modelFile,this->monitoringPointManager);
    RLogger::debug("Problem setup: %s\n",problemSetup.toString().toUtf8().constData());
    RFileIO::writeAscii(modelFile,this->problemSetup);

    // Writing results values

    RLogger::debug("Results nodes: %u\n",this->RResults::nnodes);
    RFileIO::writeAscii(modelFile,this->RResults::nnodes);
    RLogger::debug("Results elements: %u\n",this->RResults::nelements);
    RFileIO::writeAscii(modelFile,this->RResults::nelements);
    RLogger::debug("variables: %u\n",this->RResults::variables.size());
    RFileIO::writeAscii(modelFile,uint(this->RResults::variables.size()));
    for (uint i=0;i<this->RResults::variables.size();i++)
    {
        RFileIO::writeAscii(modelFile,this->RResults::variables[i]);
    }

    // Writing neighbor information.
    RLogger::debug("Surface neighbors: %u\n",this->surfaceNeigs.size());
    RFileIO::writeAscii(modelFile,uint(this->surfaceNeigs.size()));
    for (uint i=0;i<this->surfaceNeigs.size();i++)
    {
        RFileIO::writeAscii(modelFile,this->surfaceNeigs[i]);
    }
    RLogger::debug("Volume neighbors: %u\n",this->volumeNeigs.size());
    RFileIO::writeAscii(modelFile,uint(this->volumeNeigs.size()));
    for (uint i=0;i<this->volumeNeigs.size();i++)
    {
        RFileIO::writeAscii(modelFile,this->volumeNeigs[i]);
    }

    // Writing support reactions. They are the last part of the file, so files
    // saved before they were added read as having none.
    RLogger::debug("Support reactions: %u\n",this->RResults::supportReactions.size());
    RFileIO::writeAscii(modelFile,uint(this->RResults::supportReactions.size()));
    for (const RSupportReaction &supportReaction : this->RResults::supportReactions)
    {
        RFileIO::writeAscii(modelFile,supportReaction);
    }
    RFileIO::writeAscii(modelFile,this->RResults::appliedLoad);

    if (!modelFile.commit())
    {
        throw RError(RError::Type::WriteFile,R_ERROR_REF,"Failed to write the file \'%s\'.",fileName.toUtf8().constData());
    }

    RProgressFinalize("Done");
} /* RModel::writeAscii */


void RModel::writeBinary(const QString &fileName) const
{
    RProgressInitialize("Writing model file");

    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    RLogger::info("Writing binary model file \'%s\'\n",fileName.toUtf8().constData());

    RSaveFile modelFile(fileName,RSaveFile::BINARY);

    if (!modelFile.open(QIODevice::WriteOnly))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",fileName.toUtf8().constData());
    }

    uint64_t nsteps = this->getNNodes()
                    + this->getNElements()
                    + this->getNPoints()
                    + this->getNLines()
                    + this->getNSurfaces()
                    + this->getNVolumes()
                    + this->getNVectorFields()
                    + this->getNScalarFields()
                    + this->getNStreamLines()
                    + this->getNCuts()
                    + this->getNIsos();
    uint64_t cstep = 0;

    RFileHeader fileHeader(R_FILE_TYPE_MODEL,RModel::version);
    RLogger::debug("File header: %s\n",fileHeader.toString().toUtf8().constData());
    RFileIO::writeBinary(modelFile,fileHeader);

    // Writing mesh/model values

    RLogger::debug("Name: '%s'\n",this->name.toUtf8().constData());
    RFileIO::writeBinary(modelFile,this->name);
    RLogger::debug("Description: '%s'\n",this->description.toUtf8().constData());
    RFileIO::writeBinary(modelFile,this->description);
    RLogger::debug("Nodes: %u\n",this->getNNodes());
    RFileIO::writeBinary(modelFile,this->getNNodes());
    for (uint i=0;i<this->getNNodes();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->nodes[i]);
    }
    RLogger::debug("Elements: %u\n",this->getNElements());
    RFileIO::writeBinary(modelFile,this->getNElements());
    for (uint i=0;i<this->getNElements();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->elements[i]);
    }
    RLogger::debug("Points: %u\n",this->getNPoints());
    RFileIO::writeBinary(modelFile,this->getNPoints());
    for (uint i=0;i<this->getNPoints();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->points[i]);
    }
    RLogger::debug("Lines: %u\n",this->getNLines());
    RFileIO::writeBinary(modelFile,this->getNLines());
    for (uint i=0;i<this->getNLines();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->lines[i]);
    }
    RLogger::debug("Surfaces: %u\n",this->getNSurfaces());
    RFileIO::writeBinary(modelFile,this->getNSurfaces());
    for (uint i=0;i<this->getNSurfaces();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->surfaces[i]);
    }
    RLogger::debug("Volumes: %u\n",this->getNVolumes());
    RFileIO::writeBinary(modelFile,this->getNVolumes());
    for (uint i=0;i<this->getNVolumes();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->volumes[i]);
    }
    RLogger::debug("Vector fields: %u\n",this->getNVectorFields());
    RFileIO::writeBinary(modelFile,this->getNVectorFields());
    for (uint i=0;i<this->getNVectorFields();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->vectorFields[i]);
    }
    RLogger::debug("Scalar fields: %u\n",this->getNScalarFields());
    RFileIO::writeBinary(modelFile,this->getNScalarFields());
    for (uint i=0;i<this->getNScalarFields();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->scalarFields[i]);
    }
    RLogger::debug("Stream lines: %u\n",this->getNStreamLines());
    RFileIO::writeBinary(modelFile,this->getNStreamLines());
    for (uint i=0;i<this->getNStreamLines();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->streamLines[i]);
    }
    RLogger::debug("Cuts: %u\n",this->getNCuts());
    RFileIO::writeBinary(modelFile,this->getNCuts());
    for (uint i=0;i<this->getNCuts();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->cuts[i]);
    }
    RLogger::debug("ISOs: %u\n",this->getNIsos());
    RFileIO::writeBinary(modelFile,this->getNIsos());
    for (uint i=0;i<this->getNIsos();i++)
    {
        RProgressPrint(cstep++,nsteps);
        RFileIO::writeBinary(modelFile,this->isos[i]);
    }
    RFileIO::writeBinary(modelFile,this->modelData);

    // Writing problem values

    RLogger::debug("Task tree ...\n");
    RFileIO::writeBinary(modelFile,this->taskTree);
    RLogger::debug("Time solver ...\n");
    RFileIO::writeBinary(modelFile,this->timeSolver);
    RLogger::debug("Matrix solver configuration (CG) ...\n");
    RFileIO::writeBinary(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::CG));
    RLogger::debug("Matrix solver configuration (GMRES) ...\n");
    RFileIO::writeBinary(modelFile,this->getMatrixSolverConf(RMatrixSolverConf::GMRES));
    RLogger::debug("Monitoring points manager ...\n");
    RFileIO::writeBinary(modelFile,this->monitoringPointManager);
    RLogger::debug("Problem setup: %s\n",problemSetup.toString().toUtf8().constData());
    RFileIO::writeBinary(modelFile,this->problemSetup);

    // Writing results values

    RLogger::debug("Results nodes: %u\n",this->RResults::nnodes);
    RFileIO::writeBinary(modelFile,this->RResults::nnodes);
    RLogger::debug("Results elements: %u\n",this->RResults::nelements);
    RFileIO::writeBinary(modelFile,this->RResults::nelements);
    RLogger::debug("variables: %u\n",this->RResults::variables.size());
    RFileIO::writeBinary(modelFile,uint(this->RResults::variables.size()));
    for (uint i=0;i<this->RResults::variables.size();i++)
    {
        RFileIO::writeBinary(modelFile,this->RResults::variables[i]);
    }

    // Writing neighbor information.
    RLogger::debug("Surface neighbors: %u\n",this->surfaceNeigs.size());
    RFileIO::writeBinary(modelFile,uint(this->surfaceNeigs.size()));
    for (uint i=0;i<this->surfaceNeigs.size();i++)
    {
        RFileIO::writeBinary(modelFile,this->surfaceNeigs[i]);
    }
    RLogger::debug("Volume neighbors: %u\n",this->volumeNeigs.size());
    RFileIO::writeBinary(modelFile,uint(this->volumeNeigs.size()));
    for (uint i=0;i<this->volumeNeigs.size();i++)
    {
        RFileIO::writeBinary(modelFile,this->volumeNeigs[i]);
    }

    // Writing support reactions. They are the last part of the file, so files
    // saved before they were added read as having none.
    RLogger::debug("Support reactions: %u\n",this->RResults::supportReactions.size());
    RFileIO::writeBinary(modelFile,uint(this->RResults::supportReactions.size()));
    for (const RSupportReaction &supportReaction : this->RResults::supportReactions)
    {
        RFileIO::writeBinary(modelFile,supportReaction);
    }
    RFileIO::writeBinary(modelFile,this->RResults::appliedLoad);

    if (!modelFile.commit())
    {
        throw RError(RError::Type::WriteFile,R_ERROR_REF,"Failed to write the file \'%s\'.",fileName.toUtf8().constData());
    }

    RProgressFinalize("Done");
} /* RModel::writeBinary */


namespace
{

    //! Number of corner nodes two elements must share to be neighbors (0 = element has no neighbors).
    uint findNNeighborCornerNodes(RElementType type)
    {
        if (R_ELEMENT_TYPE_IS_SURFACE(type))
        {
            return 2;
        }
        if (RElement::getLinearType(type) == R_ELEMENT_TETRA1)
        {
            return 3;
        }
        if (type == R_ELEMENT_HEXA1)
        {
            return 4;
        }
        return 0;
    }

    //! Find neighbors of all elements for which isCandidate returns true.
    //! Two elements are neighbors if both require the same number of shared corner nodes
    //! and they share exactly that many distinct corner nodes.
    //! Only elements sharing a corner node are compared, using a node to element table.
    template <typename IsCandidate>
    std::vector<RUVector> findElementNeighbors(const std::vector<RElement> &elements, uint nNodes, IsCandidate isCandidate)
    {
        const uint nElements = uint(elements.size());

        std::vector<RUVector> neigs(nElements);

        // Distinct corner nodes of candidate elements (0 corners = not a candidate).
        std::vector<std::array<uint,8>> corners(nElements);
        std::vector<uint8_t> nCorners(nElements,0);
        std::vector<uint8_t> nShared(nElements,0);
        RUVector candidates;
        candidates.reserve(nElements);

        for (uint i=0;i<nElements;i++)
        {
            const RElement &element = elements[i];
            if (!isCandidate(element.getType()))
            {
                continue;
            }
            nShared[i] = uint8_t(findNNeighborCornerNodes(element.getType()));
            if (nShared[i] == 0)
            {
                continue;
            }
            const uint nc = std::min(RElement::getNCornerNodes(element.getType()),uint(corners[i].size()));
            for (uint j=0;j<nc;j++)
            {
                const uint nodeID = element.getNodeId(j);
                if (nodeID >= nNodes || std::find(corners[i].begin(),corners[i].begin()+nCorners[i],nodeID) != corners[i].begin()+nCorners[i])
                {
                    continue;
                }
                corners[i][nCorners[i]++] = nodeID;
            }
            candidates.push_back(i);
        }

        // Node to element table (compressed rows). Element IDs of each node are ascending.
        std::vector<uint> nodeOffsets(size_t(nNodes)+1,0);
        for (uint elementID : candidates)
        {
            for (uint j=0;j<nCorners[elementID];j++)
            {
                nodeOffsets[size_t(corners[elementID][j])+1]++;
            }
        }
        for (size_t i=0;i<nNodes;i++)
        {
            nodeOffsets[i+1] += nodeOffsets[i];
        }
        std::vector<uint> nodeElements(nodeOffsets[nNodes]);
        {
            std::vector<uint> fill(nodeOffsets.begin(),nodeOffsets.end()-1);
            for (uint elementID : candidates)
            {
                for (uint j=0;j<nCorners[elementID];j++)
                {
                    nodeElements[fill[corners[elementID][j]]++] = elementID;
                }
            }
        }

        const int64_t nCandidates = int64_t(candidates.size());
        const int64_t progressStep = std::max(int64_t(1),nCandidates/100);
        int64_t nProcessed = 0;

#pragma omp parallel
        {
            std::vector<std::pair<uint,uint>> sharedCount;
            sharedCount.reserve(64);

#pragma omp for schedule(dynamic,1024)
            for (int64_t i=0;i<nCandidates;i++)
            {
                const uint elementID = candidates[size_t(i)];

                sharedCount.clear();
                for (uint j=0;j<nCorners[elementID];j++)
                {
                    const uint nodeID = corners[elementID][j];
                    for (uint k=nodeOffsets[nodeID];k<nodeOffsets[size_t(nodeID)+1];k++)
                    {
                        const uint otherID = nodeElements[k];
                        if (otherID == elementID || nShared[otherID] != nShared[elementID])
                        {
                            continue;
                        }
                        auto iter = std::find_if(sharedCount.begin(),sharedCount.end(),[otherID](const std::pair<uint,uint> &item)
                        {
                            return item.first == otherID;
                        });
                        if (iter == sharedCount.end())
                        {
                            sharedCount.emplace_back(otherID,1);
                        }
                        else
                        {
                            iter->second++;
                        }
                    }
                }

                RUVector &elementNeigs = neigs[elementID];
                for (const std::pair<uint,uint> &item : sharedCount)
                {
                    if (item.second == nShared[elementID])
                    {
                        elementNeigs.push_back(item.first);
                    }
                }
                std::sort(elementNeigs.begin(),elementNeigs.end());

                if ((i+1) % progressStep == 0)
                {
#pragma omp critical
                    {
                        nProcessed += progressStep;
                        RProgressPrint(uint64_t(std::min(nProcessed,nCandidates)),uint64_t(nCandidates));
                    }
                }
            }
        }

        return neigs;
    }

}

std::vector<RUVector> RModel::findSurfaceNeighbors() const
{
    RLogger::info("Finding surface neighbors\n");
    RLogger::indent();
    RProgressInitialize("Finding surface neighbors");

    std::vector<RUVector> neigs = findElementNeighbors(this->elements,this->getNNodes(),[](RElementType type)
    {
        return R_ELEMENT_TYPE_IS_SURFACE(type);
    });

    RProgressFinalize();
    RLogger::unindent();
    return neigs;
} /* RModel::findSurfaceNeighbors */

std::vector<RUVector> RModel::findVolumeNeighbors() const
{
    RLogger::info("Finding volume neighbors\n");
    RLogger::indent();
    RProgressInitialize("Finding volume neighbors");

    std::vector<RUVector> neigs = findElementNeighbors(this->elements,this->getNNodes(),[](RElementType type)
    {
        return R_ELEMENT_TYPE_IS_VOLUME(type);
    });

    RProgressFinalize();
    RLogger::unindent();
    return neigs;
} /* RModel::findVolumeNeighbors */


void RModel::markSurfaceNeighbors(uint elementID,
                                 double angle,
                                 const std::vector<RUVector> &neighbors,
                                 std::vector<uint> &marks)
{
    uint cElementID;
    uint nElementID;
    double cnAngle;
    bool cposChanged;
    int cpos = 0;
    std::vector<uint> stack;
    stack.resize(this->getNElements());
    stack[uint(cpos)] = elementID;
    RR3Vector cNormal;
    RR3Vector nNormal;

    while (cpos >= 0)
    {
        cposChanged = false;
        cElementID = stack[uint(cpos)];
        for (uint i=0;i<neighbors[cElementID].size();i++)
        {
            nElementID = neighbors[cElementID][i];

            if (marks[cElementID] == marks[nElementID])
            {
                continue;
            }

            if (!this->getElement(cElementID).findNormal(this->nodes,cNormal[0],cNormal[1],cNormal[2]))
            {
                RLogger::warning("Failed to find normal for element \'%u\'.\n",cElementID);
                continue;
            }
            if (!this->getElement(nElementID).findNormal(this->nodes,nNormal[0],nNormal[1],nNormal[2]))
            {
                RLogger::warning("Failed to find normal for element \'%u\'.\n",nElementID);
                continue;
            }

            cnAngle = R_RAD_TO_DEG(RR3Vector::angle(cNormal,nNormal));

            if (cnAngle <= angle || cnAngle >= (360.0 - angle))
            {
                marks[nElementID] = marks[cElementID];
                stack[uint(++cpos)] = nElementID;
                cposChanged = true;
                break;
            }
        }
        if (!cposChanged)
        {
            cpos--;
        }
    }
} /* RModel::markSurfaceNeighbors */


void RModel::addEntityGroupIdReference(uint entityGroupId)
{
    for (uint i=0;i<this->getNVectorFields();i++)
    {
        std::vector<uint> &groupIDs(this->getVectorField(i).getElementGroupIDs());
        for (uint j=0;j<groupIDs.size();j++)
        {
            if (groupIDs[j] >= entityGroupId)
            {
                groupIDs[j]++;
            }
        }
    }
    for (uint i=0;i<this->getNScalarFields();i++)
    {
        std::vector<uint> &groupIDs(this->getScalarField(i).getElementGroupIDs());
        for (uint j=0;j<groupIDs.size();j++)
        {
            if (groupIDs[j] >= entityGroupId)
            {
                groupIDs[j]++;
            }
        }
    }
    for (uint i=0;i<this->getNCuts();i++)
    {
        std::vector<uint> &groupIDs(this->getCut(i).getElementGroupIDs());
        for (uint j=0;j<groupIDs.size();j++)
        {
            if (groupIDs[j] >= entityGroupId)
            {
                groupIDs[j]++;
            }
        }
    }
    for (uint i=0;i<this->getNIsos();i++)
    {
        std::vector<uint> &groupIDs(this->getIso(i).getElementGroupIDs());
        for (uint j=0;j<groupIDs.size();j++)
        {
            if (groupIDs[j] >= entityGroupId)
            {
                groupIDs[j]++;
            }
        }
    }
} /* RModel::addEntityGroupIdReference */


void RModel::removeEntityGroupIdReference(uint entityGroupId)
{
    for (uint i=0;i<this->getNVectorFields();i++)
    {
        this->getVectorField(i).removeElementGroupID(entityGroupId,true);
    }
    for (uint i=0;i<this->getNScalarFields();i++)
    {
        this->getScalarField(i).removeElementGroupID(entityGroupId,true);
    }
    for (uint i=0;i<this->getNCuts();i++)
    {
        this->getCut(i).removeElementGroupID(entityGroupId,true);
    }
    for (uint i=0;i<this->getNIsos();i++)
    {
        this->getIso(i).removeElementGroupID(entityGroupId,true);
    }
}

void RModel::updateEntityGroupIdReferences(const QMap<REntityGroupType, RUVector> oldMap)
{
    QMap<REntityGroupType,RUVector> newMap = this->getEntityIDMap();

    QList<uint> addGroupIDs;
    QList<uint> removeGroupIDs;

    QMap<REntityGroupType,RUVector>::const_iterator iter = newMap.constBegin();
    while (iter != newMap.constEnd())
    {
        uint oldSize = uint(oldMap[iter.key()].size());
        uint newSize = uint(iter.value().size());

        for (uint i=oldSize;i<newSize;i++)
        {
            addGroupIDs.append(iter.value().at(i));
        }

        for (uint i=newSize;i<oldSize;i++)
        {
            removeGroupIDs.append(oldMap[iter.key()].at(i));
        }

        ++iter;
    }

    std::sort(addGroupIDs.begin(),addGroupIDs.end());
    std::sort(removeGroupIDs.begin(),removeGroupIDs.end());
    std::reverse(removeGroupIDs.begin(),removeGroupIDs.end());

    foreach (uint gid, addGroupIDs)
    {
        this->addEntityGroupIdReference(gid);
    }
    foreach (uint gid, removeGroupIDs)
    {
        this->removeEntityGroupIdReference(gid);
    }
} /* RModel::removeEntityGroupIdReferences */


void RModel::generateElementDistanceVector(uint startElementID, uint maximumDistance, double separationAngle, RDistanceVector<uint> &distanceVector) const
{
    distanceVector.resize(this->getNElements(),RConstants::eod);
    distanceVector.fill(RConstants::eod);

    std::stack<uint> elementStack;

    uint elementID = startElementID;
    uint distance = 0;

    RR3Vector n1;
    RR3Vector n2;

    do
    {
        bool popPrevious = true;
        if (distance <= maximumDistance)
        {
            distanceVector[elementID] = distance;
            if (distance < maximumDistance)
            {
                this->getElement(elementID).findNormal(this->nodes,n1[0],n1[1],n1[2]);
                const std::vector<uint> *neighborIDs = this->getNeighborIDs(elementID);
                if (neighborIDs)
                {
                    for (uint i=0;i<neighborIDs->size();i++)
                    {
                        if (distanceVector[neighborIDs->at(i)] > distanceVector[elementID] + 1)
                        {
                            this->getElement(neighborIDs->at(i)).findNormal(this->nodes,n2[0],n2[1],n2[2]);
                            if (RR3Vector::angle(n1,n2) < separationAngle)
                            {
                                elementStack.push(elementID);
                                elementID = neighborIDs->at(i);
                                distance ++;
                                popPrevious = false;
                                break;
                            }
                        }
                    }
                }
            }
        }
        if (popPrevious &&elementStack.size() > 0)
        {
            elementID = elementStack.top();
            distance = distanceVector[elementID];
            elementStack.pop();
        }
    } while (elementID != startElementID);
} /* RModel::generateElementDistanceVector */


uint RModel::findNearNode(const RNode &node, double tolerance, bool findNearest, uint nodeID) const
{
    uint nn = this->getNNodes();
    uint nearNode = RConstants::eod;
    double minDistance = DBL_MAX;

    for (uint i=0;i<nn;i++)
    {
        if (i == nodeID)
        {
            continue;
        }
        if (tolerance == 0.0)
        {
            if (this->getNode(i) == node)
            {
                nearNode = i;
                break;
            }
        }
        else
        {
            double distance = this->getNode(i).getDistance(node);
            if (distance < tolerance)
            {
                if (distance < minDistance)
                {
                    minDistance = distance;
                    nearNode = i;
                    if (!findNearest)
                    {
                        break;
                    }
                }
            }
        }
    }

    return nearNode;
} /* RModel::findNearNode */


QString RModel::readJson(const QString &fileName)
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    RLogger::info("Reading json model file \'%s\'\n",fileName.toUtf8().constData());

    QFile modelFile(fileName);

    if (!modelFile.open(QIODevice::ReadOnly))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",fileName.toUtf8().constData());
    }

    QJsonParseError parseError;
    QByteArray text = modelFile.readAll();
    modelFile.close();
    // Extension does not decide, some programs uncompress a file and keep its name.
    if (RGzip::isCompressed(text))
    {
        text = RGzip::uncompress(text);
    }
    const QJsonDocument document = QJsonDocument::fromJson(text,&parseError);

    if (parseError.error != QJsonParseError::NoError)
    {
        throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"Failed to parse the file \'%s\' at position %lld: %s.",
                     fileName.toUtf8().constData(),
                     static_cast<long long>(parseError.offset),
                     parseError.errorString().toUtf8().constData());
    }

    const QJsonObject json = document.object();

    if (json[jsonLinkKey].isString() && !json[jsonLinkKey].toString().isEmpty())
    {
        const QString targetFileName = RFileUtils::findLinkTargetFileName(fileName,json[jsonLinkKey].toString());
        RLogger::info("File \'%s\' is a link file pointing to \'%s\'\n",fileName.toUtf8().constData(),targetFileName.toUtf8().constData());
        return targetFileName;
    }

    // Any Json object can be converted to a model, therefore make sure that it is one.
    if (!json["nodes"].isArray() || !json["elements"].isArray())
    {
        throw RError(RError::Type::InvalidFileFormat,R_ERROR_REF,"File \'%s\' does not contain a model.",fileName.toUtf8().constData());
    }

    RModel model = RModel::fromJson(json);

    checkElementNodes(model);
    checkGroupElements(model);

    removeInvalidGroupIDs(model.vectorFields,model.getNElementGroups());
    removeInvalidGroupIDs(model.scalarFields,model.getNElementGroups());
    removeInvalidGroupIDs(model.cuts,model.getNElementGroups());
    removeInvalidGroupIDs(model.isos,model.getNElementGroups());

    // Results are optional, their size must follow the mesh.
    model.nnodes = model.getNNodes();
    model.nelements = model.getNElements();
    for (uint i=model.getNVariables();i>0;i--)
    {
        const RVariable &rVariable = model.getVariable(i-1);
        if (rVariable.getApplyType() != R_VARIABLE_APPLY_NODE && rVariable.getApplyType() != R_VARIABLE_APPLY_ELEMENT)
        {
            continue;
        }
        const uint nValues = (rVariable.getApplyType() == R_VARIABLE_APPLY_NODE) ? model.getNNodes() : model.getNElements();
        bool matches = true;
        for (uint j=0;j<rVariable.getNVectors();j++)
        {
            matches = matches && (rVariable[j].size() == nValues);
        }
        if (!matches)
        {
            RLogger::warning("Results of variable \'%s\' do not match the mesh and were removed.\n",rVariable.getName().toUtf8().constData());
            model.removeVariable(i-1);
        }
    }

    if (!neighborsValid(model.surfaceNeigs,model.getNElements()) ||
        !neighborsValid(model.volumeNeigs,model.getNElements()))
    {
        RLogger::info("Calculating element neighbors\n");
        model.setSurfaceNeighbors(model.findSurfaceNeighbors());
        model.setVolumeNeighbors(model.findVolumeNeighbors());
    }

    // Indented file has a line break behind the opening bracket.
    const QByteArray begin = text.left(64).trimmed();
    model.jsonCompact = !(begin.startsWith("{\n") || begin.startsWith("{\r"));

    this->RModel::operator =(model);

    return QString();
} /* RModel::readJson */


void RModel::writeJson(const QString &fileName) const
{
    if (fileName.isEmpty())
    {
        throw RError(RError::Type::InvalidFileName,R_ERROR_REF,"No file name was provided.");
    }

    RLogger::info("Writing json model file \'%s\'\n",fileName.toUtf8().constData());

    const bool compressed = (RFileUtils::getExtension(fileName) == RModel::getJsonFileExtension(true));

    // Indentation takes most of the file.
    QByteArray text = QJsonDocument(this->toJson()).toJson(this->jsonCompact || compressed ? QJsonDocument::Compact : QJsonDocument::Indented);
    if (compressed)
    {
        text = RGzip::compress(text);
    }

    QSaveFile modelFile(fileName);

    if (!modelFile.open(QIODevice::WriteOnly))
    {
        throw RError(RError::Type::OpenFile,R_ERROR_REF,"Failed to open the file \'%s\'.",fileName.toUtf8().constData());
    }

    if (modelFile.write(text) != text.size() || !modelFile.commit())
    {
        throw RError(RError::Type::WriteFile,R_ERROR_REF,"Failed to write the file \'%s\'.",fileName.toUtf8().constData());
    }
} /* RModel::writeJson */
