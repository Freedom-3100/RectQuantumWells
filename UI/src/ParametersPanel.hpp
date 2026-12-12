#ifndef RECTQUANTUMWELLS_PARAMETERSPANEL_HPP
#define RECTQUANTUMWELLS_PARAMETERSPANEL_HPP

#include <QGroupBox>
#include <functional>

#include "SystemDescriptor.hpp"

class QFormLayout;

class ParametersPanel final : public QGroupBox {
    Q_OBJECT

public:
    explicit ParametersPanel(QWidget *parent = nullptr);

    void setParameters(const std::vector<ParameterSpec> &specs, const ParameterValues &canonicalValues,
                       Constants::UnitSystem units);
    void setParameterValue(const QString &key, double canonicalValue);

signals:
    void parameterChanged(const QString &key, double canonicalValue);
    void parameterPreviewed(const QString &key, double canonicalValue);
    void sliderDraggingChanged(bool dragging);

private:
    void addInput(const ParameterSpec &spec, double canonicalValue, Constants::UnitSystem units);

    QFormLayout *m_layout;
    QMap<QString, std::function<void(double)>> m_setters;
};

#endif
