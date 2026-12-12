//
// Created by Mikhail on 06.11.2026.
//

#ifndef RECTQUANTUMWELLS_SYSTEMDESCRIPTOR_HPP
#define RECTQUANTUMWELLS_SYSTEMDESCRIPTOR_HPP

#include <QMap>
#include <QString>
#include <cmath>
#include <stdexcept>
#include <vector>

#include "QuantumProblem.hpp"

/// Физическая размерность параметра — позволяет автоматически переводить введённые значения при смене UnitSystem
enum class ParameterDimension {
    Energy,
    Length,
    Dimensionless
};

inline double convertParameterValue(const double value,
                                    const ParameterDimension dimension,
                                    const Constants::UnitSystem from,
                                    const Constants::UnitSystem to) {
    switch (dimension) {
        case ParameterDimension::Energy:
            return Constants::Convert::energy(value, from, to);
        case ParameterDimension::Length:
            return Constants::Convert::length(value, from, to);
        case ParameterDimension::Dimensionless:
            return value;
    }
    return value;
}

/// Описание одного вводимого параметра: по нему панель параметров сама строит поле ввода
struct ParameterSpec {
    QString key; // Идентификатор параметра в ParameterValues
    QString label; // Подпись в интерфейсе
    ParameterDimension dimension; // Размерность для конвертации между системами единиц
    double minimum;
    double maximum;
    double defaultValue;
    double step;
};

struct ParameterLink {
    QString primaryKey; // Its value is copied when the link is enabled.
    QString secondaryKey;
};

/// Значения параметров: ключ ParameterSpec::key -> значение
using ParameterValues = QMap<QString, double>;

inline double requireParameter(const ParameterValues &values, const QString &key) {
    const auto it = values.constFind(key);
    if (it == values.cend() || !std::isfinite(it.value())) {
        throw std::invalid_argument("Отсутствует или некорректен параметр " + key.toStdString());
    }
    return it.value();
}

/**
 * @brief Адаптер между UI и конкретной квантовой системой из ядра.
 *
 * Описывает поля ввода в эВ и нм и передаёт их значения фабрике задачи из CoreLib.
 */
class SystemDescriptor {
public:
    virtual ~SystemDescriptor() = default;

    /// Название для списка выбора
    [[nodiscard]] virtual QString displayName() const = 0;

    [[nodiscard]] virtual std::vector<ParameterSpec> parameters() const = 0;

    [[nodiscard]] virtual std::vector<ParameterLink> parameterLinks() const { return {}; }

    [[nodiscard]] virtual QuantumProblem makeProblem(const ParameterValues &canonicalValues) const = 0;
};

#endif //RECTQUANTUMWELLS_SYSTEMDESCRIPTOR_HPP
