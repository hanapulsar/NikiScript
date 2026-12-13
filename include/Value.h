#pragma once
#include <string>
#include <stdexcept>
#include <sstream>

enum class EValueType { Int, Double };

struct Value {
    EValueType type = EValueType::Int;
    int intVal = 0;
    double doubleVal = 0.0;

    Value() = default;
    Value(int v) : type(EValueType::Int), intVal(v), doubleVal(0.0) {}
    Value(double v) : type(EValueType::Double), intVal(0), doubleVal(v) {}

    bool isDouble() const { return type == EValueType::Double; }
    
    int asInt() const {
        return isDouble() ? static_cast<int>(doubleVal) : intVal;
    }
    
    double asDouble() const {
        return isDouble() ? doubleVal : static_cast<double>(intVal);
    }

    bool asBool() const {
        return isDouble() ? (doubleVal != 0.0) : (intVal != 0);
    }

    std::string toString() const {
        if (type == EValueType::Int) {
            return std::to_string(intVal);
        }
        std::ostringstream ss;
        ss << doubleVal;
        return ss.str();
    }
};

// Хелперы
inline Value operator+(const Value& a, const Value& b) {
    if (a.isDouble() || b.isDouble()) {
        return Value(a.asDouble() + b.asDouble());
    }
    return Value(a.intVal + b.intVal);
}

inline Value operator-(const Value& a, const Value& b) {
    if (a.isDouble() || b.isDouble()) {
        return Value(a.asDouble() - b.asDouble());
    }
    return Value(a.intVal - b.intVal);
}

inline Value valEqual(const Value& a, const Value& b) {
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() == b.asDouble())
        : (a.intVal == b.intVal);
    return Value(res ? 1 : 0);
}

inline Value valLess(const Value& a, const Value& b) {
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() < b.asDouble())
        : (a.intVal < b.intVal);
    return Value(res ? 1 : 0);
}

inline Value valGreater(const Value& a, const Value& b) {
    bool res = (a.isDouble() || b.isDouble())
        ? (a.asDouble() > b.asDouble())
        : (a.intVal > b.intVal);
    return Value(res ? 1 : 0);
}

inline bool operator==(const Value& a, const Value& b) {
    if (a.isDouble() || b.isDouble()) {
        return a.asDouble() == b.asDouble();
    }
    return a.intVal == b.intVal;
}

inline bool operator!=(const Value& a, const Value& b) {
    return !(a == b);
}