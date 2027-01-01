#include <rbl_utils.h>

#include "rml_json.h"
#include "rml_matrix_solver_conf.h"

typedef struct _RMatrixSolverDesc
{
    QString name;
    QString id;
} RMatrixSolverDesc;

static RMatrixSolverDesc matrixSolverDesc [] =
{
    { "None", "NONE" },
    { "Conjugate Gradient", "mxs-CG" },
    { "Generalized Minimal Residual", "mxs-GMRES" }
};

void RMatrixSolverConf::_init(const RMatrixSolverConf *pMatrixSolver)
{
    if (pMatrixSolver)
    {
        this->type = pMatrixSolver->type;
        this->nInnerIterations = pMatrixSolver->nInnerIterations;
        this->nOuterIterations = pMatrixSolver->nOuterIterations;
        this->solverCvgValue = pMatrixSolver->solverCvgValue;
        this->outputFrequency = pMatrixSolver->outputFrequency;
        this->outputFileName = pMatrixSolver->outputFileName;
    }
}

RMatrixSolverConf::RMatrixSolverConf(RMatrixSolverType type)
    : type(type)
    , nInnerIterations(10)
    , nOuterIterations(1000)
    , solverCvgValue(RConstants::eps)
    , outputFrequency(100)
{
    switch (this->type)
    {
        case CG:
        {
            nInnerIterations = 10;
            nOuterIterations = 1000;
            break;
        }
        case GMRES:
        {
            // Restarts throw away what was learned about the matrix. Ten iterations are
            // not enough for most flow problems, which then end with a wrong solution.
            nInnerIterations = 200;
            nOuterIterations = 10;
            break;
        }
    }
    this->_init();
}

RMatrixSolverConf::RMatrixSolverConf(const RMatrixSolverConf &matrixSolver)
{
    this->_init(&matrixSolver);
}

RMatrixSolverConf::~RMatrixSolverConf()
{
}

RMatrixSolverConf &RMatrixSolverConf::operator =(const RMatrixSolverConf &matrixSolver)
{
    this->_init(&matrixSolver);
    return (*this);
}

RMatrixSolverType RMatrixSolverConf::getType(void) const
{
    return this->type;
}

void RMatrixSolverConf::setType(RMatrixSolverType type)
{
    this->type = type;
}

unsigned int RMatrixSolverConf::getNInnerIterations(void) const
{
    return this->nInnerIterations;
}

void RMatrixSolverConf::setNInnerIterations(unsigned int nInnerIterations)
{
    this->nInnerIterations = nInnerIterations;
}

unsigned int RMatrixSolverConf::getNOuterIterations(void) const
{
    return this->nOuterIterations;
}

void RMatrixSolverConf::setNOuterIterations(unsigned int nOuterIterations)
{
    this->nOuterIterations = nOuterIterations;
}

double RMatrixSolverConf::getSolverCvgValue(void) const
{
    return this->solverCvgValue;
}

void RMatrixSolverConf::setSolverCvgValue(double solverCvgValue)
{
    this->solverCvgValue = solverCvgValue;
}

unsigned int RMatrixSolverConf::getOutputFrequency(void) const
{
    return this->outputFrequency;
}

void RMatrixSolverConf::setOutputFrequency(unsigned int outputFrequency)
{
    this->outputFrequency = outputFrequency;
}

const QString &RMatrixSolverConf::getOutputFileName(void) const
{
    return this->outputFileName;
}

void RMatrixSolverConf::setOutputFileName(const QString &outputFileName)
{
    this->outputFileName = outputFileName;
}

const QString &RMatrixSolverConf::getName(RMatrixSolverType type)
{
    return matrixSolverDesc[type].name;
}

const QString &RMatrixSolverConf::getId(RMatrixSolverType type)
{
    return matrixSolverDesc[type].id;
}

RMatrixSolverConf RMatrixSolverConf::fromJson(const QJsonObject &json)
{
    RMatrixSolverConf matrixSolverConf;

    if (int type = 0; RJson::read(json,"type",type) && type >= RMatrixSolverConf::None && type < RMatrixSolverConf::NTypes)
    {
        // Default values depend on the type.
        matrixSolverConf = RMatrixSolverConf(type);
    }
    RJson::read(json,"nInnerIterations",matrixSolverConf.nInnerIterations);
    RJson::read(json,"nOuterIterations",matrixSolverConf.nOuterIterations);
    RJson::read(json,"solverCvgValue",matrixSolverConf.solverCvgValue);
    RJson::read(json,"outputFrequency",matrixSolverConf.outputFrequency);

    return matrixSolverConf;
}

QJsonObject RMatrixSolverConf::toJson() const
{
    QJsonObject jObject;

    jObject["type"] = this->type;
    jObject["nInnerIterations"] = qint64(this->nInnerIterations);
    jObject["nOuterIterations"] = qint64(this->nOuterIterations);
    jObject["solverCvgValue"] = RJson::fromDouble(this->solverCvgValue);
    jObject["outputFrequency"] = qint64(this->outputFrequency);

    return jObject;
}
