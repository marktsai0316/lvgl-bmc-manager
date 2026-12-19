#pragma once
#include <stdexcept>
#include <vector>
#include <array>
struct Unreachable11:std::runtime_error { using std::runtime_error::runtime_error; };
#include <string>
#include <functional>
#include <cmath>
#include <limits>
struct Sensor {
    std::string id,name,unit;
    double value=NAN,warn=NAN,critical=NAN;
    bool low=false;
    std::string state() const {
        if(!std::isfinite(value)) return "Unknown";
        if(low?value<=critical:value>=critical) return "Critical";
        if(low?value<=warn:value>=warn) return "Warning";
        return "OK";
    }
};
using Samples=std::vector<Sensor>;
struct Point {long long ms; double value; std::string state;};
using Series=std::vector<Point>;
using Reader=std::function<Samples()>;
void record(const std::string&,Samples&,long long);
Series history(const std::string&,const std::string&,long long,long long);
Samples lastSamples(const std::string&);
void limitsFor(const std::string&,Sensor&,bool reset);
void sensorTables();
constexpr long long slot112=900000;
using Trend112=std::array<int,97>;
void observe112(const std::string&,long long,bool);
Trend112 trend112(long long);
