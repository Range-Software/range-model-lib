#ifndef RML_RESULTS_H
#define RML_RESULTS_H

#include <QJsonObject>

#include <vector>

#include <rbl_r3vector.h>

#include "rml_support_reaction.h"
#include "rml_variable.h"

//! Results class.
class RResults
{

    private:

        //! Internal initialization function.
        void _init(const RResults *results = nullptr);

    protected:

        //! Number of nodes.
        unsigned int nnodes;
        //! Number of elements.
        unsigned int nelements;
        //! Variables.
        std::vector<RVariable> variables;
        //! Total reaction force of each support.
        std::vector<RSupportReaction> supportReactions;
        //! Total applied load [N], to compare with the support reactions.
        RR3Vector appliedLoad;

    public:

        //! Constructor.
        RResults();

        //! Copy constructor.
        RResults(const RResults &results);

        //! Destructor.
        ~RResults();

        //! Assignment operator.
        RResults &operator =(const RResults &results);

        //! Clear results.
        void clearResults();

        //! Return current computational time / frequency.
        double getCompTime() const;

        //! Set current computational time / frequency.
        void setCompTime(double compTime);

        //! Return number of variables.
        unsigned int getNVariables() const;

        //! Set number of node variables.
        void setNVariables(unsigned int nvariables);

        //! Return const reference to variable.
        const RVariable &getVariable(unsigned int position) const;

        //! Return reference to variable.
        RVariable &getVariable(unsigned int position);

        //! Find variable.
        //! If such variable type can not be found RConstants::eod is returned.
        unsigned int findVariable(RVariableType variableType) const;

        //! Find variable.
        //! If such variable type can not be found and create is set to false
        //! RConstants::eod is returned.
        //! If create is true and variable can not be found it will be created
        //! and its possition will be returned.
//        unsigned int findVariable(RVariableType variableType, bool create = false);

        //! Add variable.
        //! If such variable already exist it will be replaced.
        unsigned int addVariable(const RVariable &variable);

        //! Set variable.
        void setVariable(unsigned int     position,
                           const RVariable &variable);

        //! Remove variable.
        void removeVariable(uint position);

        //! Remove all variables.
        //! Support reactions are results as well and are removed too.
        void removeAllVariables();

        //! Return total reaction force of each support.
        const std::vector<RSupportReaction> &getSupportReactions() const;

        //! Return total applied load which the support reactions balance.
        const RR3Vector &getAppliedLoad() const;

        //! Set total reaction force of each support and total applied load.
        void setSupportReactions(const std::vector<RSupportReaction> &supportReactions, const RR3Vector &appliedLoad);

        //! Remove support reactions.
        void clearSupportReactions();

        //! Return number of nodes.
        unsigned int getNNodes() const;

        //! Set number of nodes.
        void setNNodes(unsigned int nnodes);

        //! Increase number of nodes by one.
        void addNode(double value = 0.0);

        //! Remove node from results at give position.
        void removeNode(unsigned int position);

        //! Return number of elements.
        unsigned int getNElements() const;

        //! Set number of elements.
        void setNElements(unsigned int nelements);

        //! Increase number of elements by one.
        void addElement(double value = 0.0);

        //! Remove element from results at give position.
        void removeElement(unsigned int position);

        //! Remove elements from results at give positions.
        //! If elementBook[i] == RConstants::eod then element will be removed.
        void removeElements(const std::vector<uint>&elementBook);

        //! Create results object from Json.
        static RResults fromJson(const QJsonObject &json);

        //! Create Json from results object.
        QJsonObject toJson() const;

};

#endif /* RML_RESULTS_H */
