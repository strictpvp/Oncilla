#pragma once

#include "core/process.hpp"

#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <vector>

class HotSpot {
public:
    explicit HotSpot(const Process& process) : process(process) {
    }

    bool load();
    void forEachClass(const std::function<void(const std::string& name, Address klass)>& action) const;

    // The descriptor uses JVM notation. A bare "L" or "[" matches any object or array
    std::optional<std::uint32_t> fieldOffset(Address klass, std::string_view name, std::string_view descriptor) const;
    std::string fieldDescriptor(Address klass, std::string_view name) const;
    Address loader(Address klass) const;
    bool instanceOf(Address object, Address klass) const;
    Address mirror(Address klass) const;
    Address reference(Address address) const;
    Address element(Address array, int index) const;
    int arrayLength(Address array) const;
    Address arrayData(Address array, std::size_t elementSize) const;
    Address klassOf(Address object) const;

    bool collecting() const;

private:
    struct Field {
        Address offset;
        Address address;
        std::string type;
    };

    struct JavaField {
        std::string name;
        std::string descriptor;
        std::uint32_t offset;
    };

    bool loadTables(const lm_module_t& jvm);
    std::vector<JavaField> javaFields(Address klass) const;
    std::optional<bool> flag(std::string_view name) const;
    bool has(const std::string& name) const;
    std::string pick(std::initializer_list<const char*> names) const;
    Address lengthOffset() const;
    std::string symbol(Address address) const;
    Address field(const char* name) const;
    Address global(const char* name) const;
    std::size_t size(const char* type) const;

    const Process& process;
    std::map<std::string, Field, std::less<>> fields;
    std::map<std::string, std::size_t, std::less<>> types;
    mutable bool missing = false;

    std::string activeField;
    bool handleMirror = false;
    bool compactHeaders = false;
    bool compressedOops = false;
    bool compressedKlasses = false;
    Address oopBase = 0;
    Address klassBase = 0;
    int oopShift = 0;
    int klassShift = 0;
};
