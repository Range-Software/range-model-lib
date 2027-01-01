#ifndef RML_PROBLEM_SETUP_H
#define RML_PROBLEM_SETUP_H

#include <QJsonObject>

#include "rml_acoustic_setup.h"
#include "rml_fluid_setup.h"
#include "rml_mesh_setup.h"
#include "rml_modal_setup.h"
#include "rml_particle_setup.h"
#include "rml_radiation_setup.h"
#include "rml_stress_setup.h"

class RProblemSetup
{

    protected:

        //! Restart solver.
        bool restart;
        //! Radiation setup.
        RRadiationSetup radiationSetup;
        //! Modal setup.
        RModalSetup modalSetup;
        //! Mesh setup.
        RMeshSetup meshSetup;
        //! Acoustic setup.
        RAcousticSetup acousticSetup;
        //! Particle setup.
        RParticleSetup particleSetup;
        //! Stress setup.
        RStressSetup stressSetup;
        //! Fluid setup.
        RFluidSetup fluidSetup;

    private:

        //! Internal initialization function.
        void _init(const RProblemSetup *pProblemSetup = nullptr);

    public:

        //! Constructor.
        RProblemSetup();

        //! Copy constructor.
        RProblemSetup(const RProblemSetup &problemSetup);

        //! Destructor.
        ~RProblemSetup();

        //! Assignment operator.
        RProblemSetup &operator =(const RProblemSetup &problemSetup);

        //! Return true if solver should be restarted.
        bool getRestart(void) const;

        //! Set wether the solver should be restarted.
        void setRestart(bool restart);

        //! Get const reference to radiation setup.
        const RRadiationSetup &getRadiationSetup(void) const;

        //! Get reference to radiation setup.
        RRadiationSetup &getRadiationSetup(void);

        //! Set radiation setup.
        void setRadiationSetup(const RRadiationSetup &radiationSetup);

        //! Get const reference to modal setup.
        const RModalSetup &getModalSetup(void) const;

        //! Get reference to modal setup.
        RModalSetup &getModalSetup(void);

        //! Set modal setup.
        void setModalSetup(const RModalSetup &modalSetup);

        //! Get const reference to mesh setup.
        const RMeshSetup &getMeshSetup(void) const;

        //! Get reference to mesh setup.
        RMeshSetup &getMeshSetup(void);

        //! Set mesh setup.
        void setMeshSetup(const RMeshSetup &meshSetup);

        //! Get const reference to acoustic setup.
        const RAcousticSetup &getAcousticSetup(void) const;

        //! Get reference to acoustic setup.
        RAcousticSetup &getAcousticSetup(void);

        //! Set acoustic setup.
        void setAcousticSetup(const RAcousticSetup &acousticSetup);

        //! Get const reference to particle setup.
        const RParticleSetup &getParticleSetup(void) const;

        //! Get reference to particle setup.
        RParticleSetup &getParticleSetup(void);

        //! Set particle setup.
        void setParticleSetup(const RParticleSetup &particleSetup);

        //! Get const reference to stress setup.
        const RStressSetup &getStressSetup(void) const;

        //! Get reference to stress setup.
        RStressSetup &getStressSetup(void);

        //! Set stress setup.
        void setStressSetup(const RStressSetup &stressSetup);

        //! Get const reference to fluid setup.
        const RFluidSetup &getFluidSetup(void) const;

        //! Get reference to fluid setup.
        RFluidSetup &getFluidSetup(void);

        //! Set fluid setup.
        void setFluidSetup(const RFluidSetup &fluidSetup);

        //! Convert to printable string.
        QString toString() const;

        //! Create problem setup object from Json.
        static RProblemSetup fromJson(const QJsonObject &json);

        //! Create Json from problem setup object.
        QJsonObject toJson() const;

        //! Allow RFileIO to access private members.
        friend class RFileIO;

};

#endif // RML_PROBLEM_SETUP_H
