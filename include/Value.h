#pragma once
#include <string>
#include <stdexcept>
#include <sstream>

enum class EValueType { Int, Double, String };

struct Value {
    EValueType type = EValueType::Int;
    int intVal = 0;
    double doubleVal = 0.0;
    std::string strVal;

    Value() = default;
    Value(int v) : type(EValueType::Int), intVal(v) {}
    Value(double v) : type(EValueType::Double), doubleVal(v) {}
    Value(const std::string& s) : type(EValueType::String), strVal(s) {}

    static Value parseFromString(const std::string& inputStr) {
        try {
            size_t idx = 0;
            int iv = std::stoi(inputStr, &idx);
            if (idx == inputStr.size()) return Value(iv);
        } catch (...) {}

        try {
            size_t idx = 0;
            double dv = std::stod(inputStr, &idx);
            if (idx == inputStr.size()) return Value(dv);
        } catch (...) {}

        return Value(inputStr);
    }

    bool isDouble() const { return type == EValueType::Double; }
    bool isString() const { return type == EValueType::String; }

    int asInt() const {
        if (isString()) throw std::runtime_error("Нельзя использовать строку как целое число");
        return isDouble() ? static_cast<int>(doubleVal) : intVal;
    }

    double asDouble() const {
        if (isString()) throw std::runtime_error("Нельзя использовать строку как вещественное число");
        return isDouble() ? doubleVal : static_cast<double>(intVal);
    }

    bool asBool() const {
        if (isString()) return !strVal.empty();
        return isDouble() ? (doubleVal != 0.0) : (intVal != 0);
    }

    std::string toString() const {
        if (type == EValueType::String) return strVal;
        if (type == EValueType::Int) return std::to_string(intVal);
        std::ostringstream ss;
        ss << doubleVal;
        return ss.str();
    }
};

inline bool operator==(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        return a.isString() && b.isString() && a.strVal == b.strVal;
    }
    if (a.isDouble() || b.isDouble()) {
        return a.asDouble() == b.asDouble();
    }
    return a.intVal == b.intVal;
}

inline bool operator!=(const Value& a, const Value& b) {
    return !(a == b);
}

inline Value operator+(const Value& a, const Value& b) {
    // Если хотя бы один операнд строка — склеиваем как строки
    if (a.isString() || b.isString()) {
        return Value(a.toString() + b.toString());
    }
    if (a.isDouble() || b.isDouble()) {
        return Value(a.asDouble() + b.asDouble());
    }
    return Value(a.intVal + b.intVal);
}

inline Value operator-(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        throw std::runtime_error("Операция '-' неприменима к строкам");
    }
    if (a.isDouble() || b.isDouble()) {
        return Value(a.asDouble() - b.asDouble());
    }
    return Value(a.intVal - b.intVal);
}

inline Value operator*(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        throw std::runtime_error("Операция '*' неприменима к строкам");
    }
    if (a.isDouble() || b.isDouble()) {
        return Value(a.asDouble() * b.asDouble());
    }
    return Value(a.intVal * b.intVal);
}

inline Value operator/(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        throw std::runtime_error("Операция '/' неприменима к строкам");
    }
    if (b.asDouble() == 0.0) {
        throw std::runtime_error("Ошибка выполнения: деление на ноль");
    }
    if (!a.isDouble() && !b.isDouble() && (a.intVal % b.intVal == 0)) {
        return Value(a.intVal / b.intVal);
    }
    return Value(a.asDouble() / b.asDouble());
}

inline Value valNeg(const Value& a) {
    if (a.isString()) {
        throw std::runtime_error("Унарный '-' неприменим к строкам");
    }
    return a.isDouble() ? Value(-a.doubleVal) : Value(-a.intVal);
}

inline Value valEqual(const Value& a, const Value& b) {
    return Value((a == b) ? 1 : 0);
}

inline Value valNotEqual(const Value& a, const Value& b) {
    return Value((a == b) ? 0 : 1);
}

inline Value valLess(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        if (!a.isString() || !b.isString()) {
            throw std::runtime_error("Нельзя сравнивать строку с числом");
        }
        return Value(a.strVal < b.strVal ? 1 : 0);
    }
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() < b.asDouble())
        : (a.intVal < b.intVal);
    return Value(res ? 1 : 0);
}

inline Value valLessEqual(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        if (!a.isString() || !b.isString()) {
            throw std::runtime_error("Нельзя сравнивать строку с числом");
        }
        return Value(a.strVal <= b.strVal ? 1 : 0);
    }
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() <= b.asDouble())
        : (a.intVal <= b.intVal);
    return Value(res ? 1 : 0);
}

inline Value valGreater(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        if (!a.isString() || !b.isString()) {
            throw std::runtime_error("Нельзя сравнивать строку с числом");
        }
        return Value(a.strVal > b.strVal ? 1 : 0);
    }
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() > b.asDouble())
        : (a.intVal > b.intVal);
    return Value(res ? 1 : 0);
}

inline Value valGreaterEqual(const Value& a, const Value& b) {
    if (a.isString() || b.isString()) {
        if (!a.isString() || !b.isString()) {
            throw std::runtime_error("Нельзя сравнивать строку с числом");
        }
        return Value(a.strVal >= b.strVal ? 1 : 0);
    }
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() >= b.asDouble())
        : (a.intVal >= b.intVal);
    return Value(res ? 1 : 0);
}

inline Value valAnd(const Value& a, const Value& b) {
    return Value((a.asBool() && b.asBool()) ? 1 : 0);
}

inline Value valOr(const Value& a, const Value& b) {
    return Value((a.asBool() || b.asBool()) ? 1 : 0);
}

inline Value valNot(const Value& a) {
    return Value((!a.asBool()) ? 1 : 0);
}
