#include "ParametersPanel.hpp"

#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLocale>
#include <QSignalBlocker>
#include <QSlider>
#include <algorithm>
#include <numeric>

#include "UiConfig.hpp"
#include "UnitLabels.hpp"

namespace {
    constexpr auto NANO = Constants::UnitSystem::Nano;

    class ScientificSpinBox final : public QDoubleSpinBox {
    public:
        ScientificSpinBox() {
            setDecimals(UiConfig::SPINBOX_INTERNAL_DECIMALS);
            setLocale(QLocale::c());
            setKeyboardTracking(false);
        }

    protected:
        QString textFromValue(double value) const override {
            return locale().toString(value, 'g', QLocale::FloatingPointShortest);
        }

        double valueFromText(const QString &text) const override {
            return numberText(text).toDouble();
        }

        QValidator::State validate(QString &text, int &) const override {
            const QString number = numberText(text);
            if (number.isEmpty() || number == QStringLiteral("-") || number == QStringLiteral("+") ||
                number.endsWith(QLatin1Char('e'), Qt::CaseInsensitive) ||
                number.endsWith(QStringLiteral("e-"), Qt::CaseInsensitive) ||
                number.endsWith(QStringLiteral("e+"), Qt::CaseInsensitive)) {
                return QValidator::Intermediate;
            }

            bool ok = false;
            const double value = number.toDouble(&ok);
            if (!ok || !std::isfinite(value)) {
                return QValidator::Invalid;
            }
            return value >= minimum() && value <= maximum() ? QValidator::Acceptable : QValidator::Intermediate;
        }

    private:
        QString numberText(QString text) const {
            if (!suffix().isEmpty() && text.endsWith(suffix())) {
                text.chop(suffix().size());
            }
            return text.trimmed();
        }
    };

    class SliderScale {
    public:
        explicit SliderScale(const ParameterSpec &spec)
            : m_minimum(spec.minimum),
              m_maximum(spec.maximum),
              m_step(std::max(spec.step, (m_maximum - m_minimum) / UiConfig::MAX_SLIDER_STEPS)),
              m_steps(static_cast<int>(std::clamp(std::ceil((m_maximum - m_minimum) / m_step),
                                                  1.0, static_cast<double>(UiConfig::MAX_SLIDER_STEPS)))) {}

        [[nodiscard]] int steps() const { return m_steps; }

        [[nodiscard]] double value(int position) const {
            return position == m_steps ? m_maximum : std::fma(m_step, position, m_minimum);
        }

        [[nodiscard]] int position(double canonical) const {
            if (canonical >= std::midpoint(value(m_steps - 1), m_maximum)) {
                return m_steps;
            }
            return std::clamp(qRound((canonical - m_minimum) / m_step), 0, m_steps - 1);
        }

    private:
        double m_minimum;
        double m_maximum;
        double m_step;
        int m_steps;
    };

    QString parameterUnit(ParameterDimension dimension, Constants::UnitSystem units) {
        const auto labels = unitLabels(units);
        switch (dimension) {
            case ParameterDimension::Energy: return labels.energy;
            case ParameterDimension::Length: return labels.length;
            case ParameterDimension::Dimensionless: return {};
        }
        return {};
    }
}

ParametersPanel::ParametersPanel(QWidget *parent)
    : QGroupBox(QStringLiteral("Параметры"), parent),
      m_layout(new QFormLayout(this)) {}

void ParametersPanel::setParameters(const std::vector<ParameterSpec> &specs, const ParameterValues &canonicalValues,
                                    Constants::UnitSystem units) {
    const QSignalBlocker blocker(this);
    m_setters.clear();
    while (m_layout->rowCount() > 0) {
        m_layout->removeRow(0);
    }
    for (const auto &spec: specs) {
        addInput(spec, requireParameter(canonicalValues, spec.key), units);
    }
}

void ParametersPanel::setParameterValue(const QString &key, double canonicalValue) {
    const auto setter = m_setters.constFind(key);
    if (setter != m_setters.cend()) {
        setter.value()(canonicalValue);
    }
}

void ParametersPanel::addInput(const ParameterSpec &spec, double canonicalValue, Constants::UnitSystem units) {
    const auto toDisplay = [dimension = spec.dimension, units](double value) {
        return convertParameterValue(value, dimension, NANO, units);
    };

    auto *spinBox = new ScientificSpinBox;
    spinBox->setObjectName(spec.key);
    spinBox->setRange(toDisplay(spec.minimum), toDisplay(spec.maximum));
    spinBox->setSingleStep(toDisplay(spec.step));
    const QString unit = parameterUnit(spec.dimension, units);
    if (!unit.isEmpty()) {
        spinBox->setSuffix(QStringLiteral(" ") + unit);
    }
    spinBox->setValue(toDisplay(canonicalValue));

    auto *slider = new QSlider(Qt::Horizontal);
    slider->setObjectName(spec.key + QStringLiteral("Slider"));
    const SliderScale scale(spec);
    slider->setRange(0, scale.steps());
    slider->setTracking(false);
    slider->setValue(scale.position(canonicalValue));

    connect(slider, &QSlider::sliderPressed, this, [this] { emit sliderDraggingChanged(true); });
    m_setters.insert(spec.key, [spinBox, slider, scale, toDisplay](double value) {
        const QSignalBlocker spinBlocker(spinBox);
        const QSignalBlocker sliderBlocker(slider);
        spinBox->setValue(toDisplay(value));
        slider->setValue(scale.position(value));
    });
    connect(slider, &QSlider::sliderMoved, this, [this, key = spec.key, spinBox, scale, toDisplay](int position) {
        const double canonical = scale.value(position);
        const QSignalBlocker blocker(spinBox);
        spinBox->setValue(toDisplay(canonical));
        emit parameterPreviewed(key, canonical);
    });

    connect(spinBox, &QDoubleSpinBox::valueChanged, this, [this, spec, units, slider, spinBox, scale](double value) {
        const double canonical = value == spinBox->minimum() ? spec.minimum :
                                 value == spinBox->maximum() ? spec.maximum :
                                 std::clamp(convertParameterValue(value, spec.dimension, units, NANO),
                                            spec.minimum, spec.maximum);
        const QSignalBlocker blocker(slider);
        slider->setValue(scale.position(canonical));
        emit parameterChanged(spec.key, canonical);
    });
    const auto commitSlider = [this, key = spec.key, spinBox, scale, toDisplay](int position) {
        const double canonical = scale.value(position);
        const QSignalBlocker blocker(spinBox);
        spinBox->setValue(toDisplay(canonical));
        emit parameterChanged(key, canonical);
    };
    connect(slider, &QSlider::valueChanged, this, commitSlider);
    connect(slider, &QSlider::sliderReleased, this, [this, slider, commitSlider] {
        // With tracking off, Qt can emit sliderReleased before committing the position.
        const int position = slider->sliderPosition();
        if (slider->value() != position) {
            const QSignalBlocker blocker(slider);
            slider->setValue(position);
            commitSlider(position);
        }
        emit sliderDraggingChanged(false);
    });

    auto *row = new QWidget;
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    rowLayout->addWidget(slider, 1);
    rowLayout->addWidget(spinBox);
    m_layout->addRow(spec.label, row);
}
