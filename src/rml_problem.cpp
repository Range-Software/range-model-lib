#include <algorithm>

#include <rbl_error.h>

#include "rml_json.h"
#include "rml_problem.h"

typedef struct _RProblemDesc
{
    QString             id;
    QString             name;
    QString             desc;
    RProblemType        type;
    RProblemTypeMask    requiredProblemTypeMask;
    RProblemTypeMask    excludedProblemTypeMask;
    bool                timeSolverEnabled;
} RProblemDesc;

const RProblemDesc problemDesc [] =
{
    {
        "prb-acoustics",
        "Acoustics",
        "Transient and harmonic (frequency domain) acoustic pressure, particle velocity, intensity and sound pressure level.",
        R_PROBLEM_ACOUSTICS,
        R_PROBLEM_NONE,
        R_PROBLEM_WAVE | R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-contaminant",
        "Contaminant dispersion",
        "Calculate distribution of \"contaminant\" in the flow field.",
        R_PROBLEM_FLUID_PARTICLE,
        R_PROBLEM_FLUID,
        R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-electrostatics",
        "Electro-statics",
        "Calculate electric field, current density and generated Joule\'s heat.",
        R_PROBLEM_ELECTROSTATICS,
        R_PROBLEM_NONE,
        R_PROBLEM_STRESS_MODAL,
        false
    },
    {
        "prb-magnetostatics",
        "Magneto-statics",
        "Calculate magnetic field.",
        R_PROBLEM_MAGNETOSTATICS,
        R_PROBLEM_ELECTROSTATICS,
        R_PROBLEM_STRESS_MODAL,
        false
    },
    {
        "prb-fluid",
        "Incompressible viscous flow",
        "Steady-state and transient flow of newtonian fluids.",
        R_PROBLEM_FLUID,
        R_PROBLEM_NONE,
        R_PROBLEM_POTENTIAL | R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-fluid-heat",
        "Heat transfer in fluids",
        "Temperature distribution in flowing fluid.",
        R_PROBLEM_FLUID_HEAT,
        R_PROBLEM_FLUID,
        R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-heat",
        "Heat transfer",
        "Steady-state and transient temperature distribution and heat flow, with simple, forced and natural convection.",
        R_PROBLEM_HEAT,
        R_PROBLEM_NONE,
        R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-radiative_heat",
        "Radiative heat transfer",
        "Solve for heat transfer between several surfaces capable of emitting and/or receiving heat (hemicube view factors).",
        R_PROBLEM_RADIATIVE_HEAT,
        R_PROBLEM_HEAT,
        R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-stress",
        "Stress analysis",
        "Static stress and linear elasto-dynamics analysis, including thermal expansion and loads from fluid pressure.",
        R_PROBLEM_STRESS,
        R_PROBLEM_NONE,
        R_PROBLEM_NONE,
        true
    },
    {
        "prb-stress-modal",
        "Modal analysis",
        "Find structure's natural frequencies and their mode shapes.",
        R_PROBLEM_STRESS_MODAL,
        R_PROBLEM_NONE,
        R_PROBLEM_ACOUSTICS | R_PROBLEM_FLUID_PARTICLE | R_PROBLEM_ELECTROSTATICS | R_PROBLEM_MAGNETOSTATICS | R_PROBLEM_FLUID | R_PROBLEM_FLUID_HEAT | R_PROBLEM_HEAT | R_PROBLEM_RADIATIVE_HEAT | R_PROBLEM_POTENTIAL | R_PROBLEM_WAVE,
        false
    },
    {
        "prb-potential",
        "Flow through porous media",
        "Calculate pressure and velocity of fluid flowing through permeable material.",
        R_PROBLEM_POTENTIAL,
        R_PROBLEM_NONE,
        R_PROBLEM_FLUID | R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-wave",
        "Wave - general",
        "Solve general wave equation for wave displacements.",
        R_PROBLEM_WAVE,
        R_PROBLEM_NONE,
        R_PROBLEM_ACOUSTICS | R_PROBLEM_STRESS_MODAL,
        true
    },
    {
        "prb-mesh",
        "Mesh reconstruction",
        "Reconstruct mesh based on provided criteria.",
        R_PROBLEM_MESH,
        R_PROBLEM_NONE,
        R_PROBLEM_NONE,
        false
    },
    {
        "prb-none",
        "",
        "",
        R_PROBLEM_NONE,
        R_PROBLEM_NONE,
        R_PROBLEM_NONE,
        false
    }
};

RProblem::RProblem()
{
    this->_init();
} /* RProblem::RProblem */


RProblem::RProblem(const RProblem &problem)
{
    this->_init(&problem);
} /* RProblem::RProblem (copy) */


RProblem::~RProblem()
{
} /* RProblem::~RProblem */


void RProblem::_init(const RProblem *pProblem)
{
    this->matrixSolverConfs.insert(RMatrixSolverConf::CG,RMatrixSolverConf(RMatrixSolverConf::CG));
    this->matrixSolverConfs.insert(RMatrixSolverConf::GMRES,RMatrixSolverConf(RMatrixSolverConf::GMRES));
    if (pProblem)
    {
        this->taskTree = pProblem->taskTree;
        this->timeSolver = pProblem->timeSolver;
        this->matrixSolverConfs = pProblem->matrixSolverConfs;
        this->monitoringPointManager = pProblem->monitoringPointManager;
        this->problemSetup = pProblem->problemSetup;
    }
} /* RProblem::_init */


const RProblemTaskItem &RProblem::getProblemTaskTree() const
{
    return this->taskTree;
} /* RProblem::getProblemTaskTree */


RProblemTaskItem &RProblem::getProblemTaskTree()
{
    return this->taskTree;
} /* RProblem::getProblemTaskTree */


void RProblem::setProblemTaskTree(const RProblemTaskItem &taskTree)
{
    this->taskTree = taskTree;
} /* RProblem::setProblemTaskTree */


const RTimeSolver &RProblem::getTimeSolver() const
{
    return this->timeSolver;
} /* RProblem::getTimeSolver */


RTimeSolver &RProblem::getTimeSolver()
{
    return this->timeSolver;
} /* RProblem::getTimeSolver */


void RProblem::setTimeSolver(const RTimeSolver &timeSolver)
{
    this->timeSolver = timeSolver;
} /* RProblem::setTimeSolver */


RMatrixSolverConf RProblem::getMatrixSolverConf(RMatrixSolverType matrixSolverType) const
{
    if (!this->matrixSolverConfs.contains(matrixSolverType))
    {
        throw RError(RError::Type::Application,R_ERROR_REF,"Invalid matrix solver type \'%d\'",matrixSolverType);
    }
    return this->matrixSolverConfs[matrixSolverType];
} /* RProblem::getMatrixSolver */


RMatrixSolverConf &RProblem::getMatrixSolverConf(RMatrixSolverType matrixSolverType)
{
    if (!this->matrixSolverConfs.contains(matrixSolverType))
    {
        throw RError(RError::Type::Application,R_ERROR_REF,"Invalid matrix solver type \'%d\'",matrixSolverType);
    }
    this->matrixSolverConfs[matrixSolverType].setType(matrixSolverType);
    return this->matrixSolverConfs[matrixSolverType];
} /* RProblem::getMatrixSolver */


const RMonitoringPointManager &RProblem::getMonitoringPointManager() const
{
    return this->monitoringPointManager;
} /* RProblem::getMonitoringPointManager */


RMonitoringPointManager &RProblem::getMonitoringPointManager()
{
    return this->monitoringPointManager;
} /* RProblem::getMonitoringPointManager */


void RProblem::setMonitoringPointManager(const RMonitoringPointManager &monitoringPointManager)
{
    this->monitoringPointManager = monitoringPointManager;
} /* RProblem::setMonitoringPointManager */


const RProblemSetup &RProblem::getProblemSetup() const
{
    return this->problemSetup;
} /* RProblem::getProblemSetup */


RProblemSetup &RProblem::getProblemSetup()
{
    return this->problemSetup;
} /* RProblem::getProblemSetup */


void RProblem::setProblemSetup(const RProblemSetup &problemSetup)
{
    this->problemSetup = problemSetup;
} /* RProblem::setProblemSetup */


RProblem &RProblem::operator = (const RProblem &problem)
{
    this->_init(&problem);
    return (*this);
} /* RProblem::operator */


RProblemType RProblem::getTypeFromId(const QString &problemId)
{
    RProblemType problemType(R_PROBLEM_NONE);


    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].id == problemId)
        {
            problemType = problemDesc[i].type;
            break;
        }
        i++;
    }

    return problemType;
} /* RProblem::getTypeFromId */


QString RProblem::getId(RProblemType type)
{
    R_ERROR_ASSERT (R_PROBLEM_TYPE_IS_VALID (type));
    QString id;
    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type == type)
        {
            id = problemDesc[i].id;
            break;
        }
        i++;
    }
    return id;
} /* RProblem::getId */


QString RProblem::getName(RProblemType type)
{
    R_ERROR_ASSERT (R_PROBLEM_TYPE_IS_VALID (type));
    QString name;
    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type == type)
        {
            name = problemDesc[i].name;
            break;
        }
        i++;
    }
    return name;
} /* RProblem::getName */


QString RProblem::getDesc(RProblemType type)
{
    R_ERROR_ASSERT (R_PROBLEM_TYPE_IS_VALID (type));

    QString desc;
    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type == type)
        {
            desc = problemDesc[i].desc;
            break;
        }
        i++;
    }
    return desc;
} /* RProblem::getDesc */


bool RProblem::getTimeSolverEnabled(RProblemTypeMask typeMask)
{
    unsigned int i = 0;

    if (typeMask == R_PROBLEM_MESH)
    {
        return false;
    }

    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type &typeMask &&problemDesc[i].type != R_PROBLEM_MESH)
        {
            if (!problemDesc[i].timeSolverEnabled)
            {
                return false;
            }
        }
        i++;
    }
    return true;
} /* RProblemMask::getTimeSolverTypeMask */


RProblemTypeMask RProblem::getRequiredProblemTypeMask(RProblemTypeMask typeMask)
{
    RProblemTypeMask reqTypeMask = R_PROBLEM_NONE;
    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type &typeMask)
        {
            reqTypeMask |= problemDesc[i].requiredProblemTypeMask;
        }
        i++;
    }
    return reqTypeMask;
} /* RProblemMask::getRequiredProblemTypeMask */


RProblemTypeMask RProblem::getExcludedProblemTypeMask(RProblemTypeMask typeMask)
{
    RProblemTypeMask excTypeMask = R_PROBLEM_NONE;
    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type &typeMask)
        {
            excTypeMask |= problemDesc[i].excludedProblemTypeMask;
        }
        i++;
    }
    return excTypeMask;
} /* RProblemMask::getTimeSolverTypeMask */


RProblemTypeMask RProblem::getSolveAfterProblemTypeMask(RProblemTypeMask typeMask)
{
    RProblemTypeMask afterTypeMask = R_PROBLEM_NONE;

    if (typeMask & R_PROBLEM_HEAT)
    {
        // Joule heat and walls coupled to the fluid.
        afterTypeMask |= R_PROBLEM_ELECTROSTATICS | R_PROBLEM_FLUID_HEAT;
    }
    if (typeMask & R_PROBLEM_STRESS)
    {
        // Thermal expansion and pressure loads.
        afterTypeMask |= R_PROBLEM_FLUID | R_PROBLEM_FLUID_HEAT | R_PROBLEM_HEAT | R_PROBLEM_RADIATIVE_HEAT | R_PROBLEM_POTENTIAL;
    }
    if (typeMask & R_PROBLEM_STRESS_MODAL)
    {
        // Prestressed modal analysis.
        afterTypeMask |= R_PROBLEM_STRESS;
    }
    if (typeMask & R_PROBLEM_MESH)
    {
        // Mesh is reconstructed from final results.
        afterTypeMask |= (R_PROBLEM_ALL | R_PROBLEM_WAVE) & ~R_PROBLEM_MESH;
    }

    return afterTypeMask;
} /* RProblemMask::getSolveAfterProblemTypeMask */


std::vector<RProblemType> RProblem::getTypes(RProblemTypeMask typeMask)
{
    R_ERROR_ASSERT (R_PROBLEM_TYPE_MASK_IS_VALID (typeMask));

    std::vector<RProblemType> types;
    unsigned int i = 0;
    while (problemDesc[i].type != R_PROBLEM_NONE)
    {
        if (problemDesc[i].type &typeMask)
        {
            types.push_back (problemDesc[i].type);
        }
        i++;
    }

    return types;
} /* RProblemMask::getTypes */


std::vector<RVariableType> RProblem::getVariableTypes(RProblemTypeMask typeMask)
{
    std::vector<RVariableType> variableTypes;
    std::vector<RProblemType> problemTypes = RProblem::getTypes(typeMask);

    for (int i=R_VARIABLE_NONE;i<R_VARIABLE_N_TYPES;i++)
    {
        RProblemTypeMask variableProblemTypeMask = RVariable::getResultsProblemTypeMask(RVariableType(i));
        for (unsigned int j=0;j<problemTypes.size();j++)
        {
            if (variableProblemTypeMask &problemTypes[j])
            {
                variableTypes.push_back(RVariableType(i));
                break;
            }
        }
    }

    return variableTypes;
} /* RProblemMask::getVariableTypes */

std::vector<RVariableType> RProblem::getComputedVariableTypes(RProblemTypeMask typeMask)
{
    // Must follow what the solvers in range-solver-lib store.
    static const struct
    {
        RProblemType type;
        std::vector<RVariableType> variableTypes;
    } computedVariables[] =
    {
        { R_PROBLEM_ACOUSTICS,      { R_VARIABLE_ACOUSTIC_INTENSITY, R_VARIABLE_ACOUSTIC_PARTICLE_VELOCITY, R_VARIABLE_ACOUSTIC_PHASE,
                                      R_VARIABLE_ACOUSTIC_PRESSURE, R_VARIABLE_ACOUSTIC_SOUND_PRESSURE_LEVEL, R_VARIABLE_POTENTIAL,
                                      R_VARIABLE_POTENTIAL_ACCELERATION, R_VARIABLE_POTENTIAL_IMAGINARY, R_VARIABLE_POTENTIAL_VELOCITY } },
        { R_PROBLEM_FLUID_PARTICLE, { R_VARIABLE_PARTICLE_CONCENTRATION, R_VARIABLE_RELATIVE_SATURATION } },
        { R_PROBLEM_ELECTROSTATICS, { R_VARIABLE_CURRENT_DENSITY, R_VARIABLE_ELECTRICAL_RESISTIVITY, R_VARIABLE_ELECTRIC_ENERGY,
                                      R_VARIABLE_ELECTRIC_FIELD, R_VARIABLE_ELECTRIC_POTENTIAL, R_VARIABLE_JOULE_HEAT } },
        { R_PROBLEM_MAGNETOSTATICS, { R_VARIABLE_MAGNETIC_FIELD } },
        { R_PROBLEM_FLUID,          { R_VARIABLE_ACCELERATION, R_VARIABLE_PRESSURE, R_VARIABLE_TURBULENT_DISSIPATION_RATE,
                                      R_VARIABLE_TURBULENT_KINETIC_ENERGY, R_VARIABLE_TURBULENT_VISCOSITY,
                                      R_VARIABLE_VELOCITY, R_VARIABLE_VOF, R_VARIABLE_Y_PLUS } },
        { R_PROBLEM_FLUID_HEAT,     { R_VARIABLE_HEAT_FLUX, R_VARIABLE_TEMPERATURE } },
        { R_PROBLEM_HEAT,           { R_VARIABLE_HEAT_FLUX, R_VARIABLE_HEAT_TRANSFER_COEFFICIENT, R_VARIABLE_TEMPERATURE } },
        { R_PROBLEM_RADIATIVE_HEAT, { R_VARIABLE_HEAT_RADIATION } },
        { R_PROBLEM_STRESS,         { R_VARIABLE_DISPLACEMENT, R_VARIABLE_FORCE, R_VARIABLE_STRESS_VON_MISES,
                                      R_VARIABLE_STRESS_X, R_VARIABLE_STRESS_Y, R_VARIABLE_STRESS_Z,
                                      R_VARIABLE_STRESS_YZ, R_VARIABLE_STRESS_XZ, R_VARIABLE_STRESS_XY,
                                      R_VARIABLE_STRESS_NORMAL, R_VARIABLE_STRESS_SHEAR,
                                      R_VARIABLE_STRUCTURAL_VELOCITY, R_VARIABLE_STRUCTURAL_ACCELERATION } },
        { R_PROBLEM_STRESS_MODAL,   { R_VARIABLE_DISPLACEMENT, R_VARIABLE_FORCE, R_VARIABLE_STRESS_VON_MISES,
                                      R_VARIABLE_STRESS_X, R_VARIABLE_STRESS_Y, R_VARIABLE_STRESS_Z,
                                      R_VARIABLE_STRESS_YZ, R_VARIABLE_STRESS_XZ, R_VARIABLE_STRESS_XY,
                                      R_VARIABLE_STRESS_NORMAL, R_VARIABLE_STRESS_SHEAR } },
        { R_PROBLEM_POTENTIAL,      { R_VARIABLE_PRESSURE, R_VARIABLE_VELOCITY } },
        { R_PROBLEM_WAVE,           { R_VARIABLE_WAVE_DISPLACEMENT } }
    };

    std::vector<RVariableType> variableTypes;

    for (const auto &entry : computedVariables)
    {
        if (!(typeMask & entry.type))
        {
            continue;
        }
        for (RVariableType variableType : entry.variableTypes)
        {
            if (std::find(variableTypes.begin(),variableTypes.end(),variableType) == variableTypes.end())
            {
                variableTypes.push_back(variableType);
            }
        }
    }

    return variableTypes;
} /* RProblem::getComputedVariableTypes */

void RProblem::sortTypesByDependency(std::vector<RProblemType> &problemTypes)
{
    std::vector<RProblemType> remainingTypes(problemTypes);
    std::vector<RProblemType> sortedTypes;
    sortedTypes.reserve(problemTypes.size());

    while (!remainingTypes.empty())
    {
        RProblemTypeMask remainingTypeMask = R_PROBLEM_NONE;
        for (RProblemType problemType : remainingTypes)
        {
            remainingTypeMask |= problemType;
        }

        // First problem type which does not wait for any other remaining one.
        std::size_t next = 0;
        for (std::size_t i=0;i<remainingTypes.size();i++)
        {
            RProblemTypeMask previousTypeMask = RProblem::getRequiredProblemTypeMask(remainingTypes[i]) | RProblem::getSolveAfterProblemTypeMask(remainingTypes[i]);
            if ((previousTypeMask & remainingTypeMask & ~remainingTypes[i]) == R_PROBLEM_NONE)
            {
                next = i;
                break;
            }
        }

        sortedTypes.push_back(remainingTypes[next]);
        remainingTypes.erase(remainingTypes.begin()+std::ptrdiff_t(next));
    }

    problemTypes = sortedTypes;
} /* RProblemMask::sortTypesByDependency */


RProblem RProblem::fromJson(const QJsonObject &json)
{
    RProblem problem;

    RJson::readObject(json,"taskTree",problem.taskTree);
    RJson::readObject(json,"timeSolver",problem.timeSolver);
    if (std::vector<RMatrixSolverConf> confs; RJson::readObjects(json,"matrixSolvers",confs))
    {
        for (const RMatrixSolverConf &conf : confs)
        {
            if (conf.getType() != RMatrixSolverConf::None)
            {
                problem.matrixSolverConfs.insert(conf.getType(),conf);
            }
        }
    }
    RJson::readObject(json,"monitoringPoints",problem.monitoringPointManager);
    RJson::readObject(json,"setup",problem.problemSetup);

    return problem;
} /* RProblem::fromJson */


QJsonObject RProblem::toJson() const
{
    QJsonObject jObject;

    jObject["taskTree"] = this->taskTree.toJson();
    jObject["timeSolver"] = this->timeSolver.toJson();
    QJsonArray jArray;
    for (const RMatrixSolverConf &conf : this->matrixSolverConfs)
    {
        jArray.append(conf.toJson());
    }
    jObject["matrixSolvers"] = jArray;
    jObject["monitoringPoints"] = this->monitoringPointManager.toJson();
    jObject["setup"] = this->problemSetup.toJson();

    return jObject;
} /* RProblem::toJson */
