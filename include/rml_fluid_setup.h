#ifndef RML_FLUID_SETUP_H
#define RML_FLUID_SETUP_H

#include <QString>
#include <QJsonObject>

#define R_TURBULENCE_MODEL_IS_VALID(_type) \
( \
    _type >= R_TURBULENCE_MODEL_NONE && \
    _type < R_TURBULENCE_MODEL_N_TYPES \
)

//! Turbulence model.
typedef enum _RTurbulenceModel
{
    //! No turbulence model, flow is laminar.
    R_TURBULENCE_MODEL_NONE = 0,
    //! Zero-equation model of Chen and Xu, turbulent viscosity is found
    //! from local velocity and distance to the nearest wall.
    R_TURBULENCE_MODEL_ZERO_EQUATION,
    //! Standard k-epsilon model, turbulent kinetic energy and its dissipation
    //! rate are carried by the flow.
    R_TURBULENCE_MODEL_K_EPSILON,
    R_TURBULENCE_MODEL_N_TYPES
} RTurbulenceModel;

class RFluidSetup
{

    public:

        //! Default turbulence intensity of the inflow.
        static const double defaultTurbulenceIntensity;

    protected:

        //! Turbulence model.
        RTurbulenceModel turbulenceModel;
        //! Turbulence intensity of the inflow, velocity fluctuation divided by
        //! inflow velocity. Used by k-epsilon model.
        double turbulenceIntensity;
        //! Track interface between two fluids.
        bool interfaceTracking;

    private:

        //! Internal initialization function.
        void _init(const RFluidSetup *pFluidSetup = nullptr);

    public:

        //! Constructor.
        RFluidSetup();

        //! Copy constructor.
        RFluidSetup(const RFluidSetup &fluidSetup);

        //! Destructor.
        ~RFluidSetup();

        //! Assignment operator.
        RFluidSetup &operator =(const RFluidSetup &fluidSetup);

        //! Return turbulence model.
        RTurbulenceModel getTurbulenceModel(void) const;

        //! Set turbulence model.
        void setTurbulenceModel(RTurbulenceModel turbulenceModel);

        //! Return turbulence intensity of the inflow.
        double getTurbulenceIntensity(void) const;

        //! Set turbulence intensity of the inflow (from 0 to 1).
        void setTurbulenceIntensity(double turbulenceIntensity);

        //! Return true if turbulence intensity is from 0 to 1.
        static bool turbulenceIntensityIsValid(double turbulenceIntensity);

        //! Return true if interface between two fluids is tracked.
        bool getInterfaceTracking(void) const;

        //! Set tracking of interface between two fluids. The fluids are found from
        //! materials of volumes, which say where each of them is at the beginning.
        //! Flow has to be transient and laminar.
        void setInterfaceTracking(bool interfaceTracking);

        //! Convert to printable string.
        QString toString() const;

        //! Return turbulence model name.
        static const QString &getTurbulenceModelName(RTurbulenceModel turbulenceModel);

        //! Create fluid setup object from Json.
        static RFluidSetup fromJson(const QJsonObject &json);

        //! Create Json from fluid setup object.
        QJsonObject toJson() const;

        //! Allow RFileIO to access private members.
        friend class RFileIO;

};

#endif // RML_FLUID_SETUP_H
