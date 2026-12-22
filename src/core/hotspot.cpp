#include "core/hotspot.hpp"

#include <algorithm>

namespace {
constexpr const char* TABLE = "BasicHashtable<mtInternal>";
constexpr const char* ENTRY = "BasicHashtableEntry<mtInternal>";
constexpr const char* BUCKET = "HashtableBucket<mtInternal>";
constexpr std::size_t FIELD_SLOTS = 6;
// Position of the class pointer inside the mark word with compact headers
constexpr int COMPACT_KLASS_SHIFT = 42;

std::string join(const char* type, const char* name) {
    return std::string(type) + "::" + name;
}

// HotSpot's UNSIGNED5 variable-length integer
std::optional<std::uint32_t> readUnsigned5(const std::vector<std::uint8_t>& data, std::size_t& position) {
    std::uint32_t sum = 0;
    for (int i = 0; i < 5; i++) {
        if (position >= data.size() || data[position] == 0) return std::nullopt;
        std::uint32_t digit = data[position++] - 1;
        sum += digit << (6 * i);
        if (digit < 191) break;
    }
    return sum;
}
}

bool HotSpot::has(const std::string& name) const {
    return fields.contains(name);
}

std::string HotSpot::pick(std::initializer_list<const char*> names) const {
    for (const char* name : names) {
        if (has(name)) return name;
    }
    missing = true;
    return {};
}

bool HotSpot::load() {
    auto jvm = process.module(JVM_LIBRARY);
    if (!jvm || !loadTables(*jvm)) return false;

    // Writing is not safe with collectors that move objects concurrently
    if (flag("UseShenandoahGC").value_or(false) || flag("UseZGC").value_or(false)) return false;

    compressedOops = flag("UseCompressedOops").value_or(false);
    // Newer JVMs dropped this flag and always compress
    compressedKlasses = flag("UseCompressedClassPointers").value_or(true);
    compactHeaders = flag("UseCompactObjectHeaders").value_or(false);
    oopBase = process.pointer(global(pick({"Universe::_narrow_oop._base", "CompressedOops::_narrow_oop._base", "CompressedOops::_base"}).c_str()));
    oopShift = process.read<int>(global(pick({"Universe::_narrow_oop._shift", "CompressedOops::_narrow_oop._shift", "CompressedOops::_shift"}).c_str())).value_or(0);
    klassBase = process.pointer(global(pick({"Universe::_narrow_klass._base", "CompressedKlassPointers::_narrow_klass._base", "CompressedKlassPointers::_base"}).c_str()));
    klassShift = process.read<int>(global(pick({"Universe::_narrow_klass._shift", "CompressedKlassPointers::_narrow_klass._shift", "CompressedKlassPointers::_shift"}).c_str())).value_or(0);
    activeField = pick({"CollectedHeap::_is_gc_active", "CollectedHeap::_is_stw_gc_active"});

    for (const char* name : {"InstanceKlass::_constants", "Klass::_name", "Klass::_super", "Klass::_java_mirror", "Symbol::_length", "Symbol::_body", "Universe::_collectedHeap"}) {
        field(name);
    }
    size("ConstantPool");
    if (missing) return false;
    handleMirror = fields.find("Klass::_java_mirror")->second.type == "OopHandle";
    if (!has("InstanceKlass::_fieldinfo_stream")) {
        field("InstanceKlass::_fields");
        field("InstanceKlass::_java_fields_count");
    }
    if (has("SystemDictionary::_dictionary")) {
        for (const char* name : {"_table_size", "_buckets"}) {
            field(join(TABLE, name).c_str());
        }
        field(join(ENTRY, "_next").c_str());
        field(join(BUCKET, "_entry").c_str());
        field("IntptrHashtableEntry::_literal");
        size(BUCKET);
    } else {
        for (const char* name : {"ClassLoaderDataGraph::_head", "ClassLoaderData::_next", "ClassLoaderData::_klasses", "Klass::_next_link"}) {
            field(name);
        }
    }
    return !missing;
}

bool HotSpot::loadTables(const lm_module_t& jvm) {
    auto value = [&](const char* name) -> Address {
        Address address = process.symbol(jvm, name);
        return address ? process.pointer(address) : 0;
    };

    Address entry = value("gHotSpotVMStructs");
    Address stride = value("gHotSpotVMStructEntryArrayStride");
    Address typeName = value("gHotSpotVMStructEntryTypeNameOffset");
    Address fieldName = value("gHotSpotVMStructEntryFieldNameOffset");
    Address isStatic = value("gHotSpotVMStructEntryIsStaticOffset");
    Address type = value("gHotSpotVMStructEntryTypeStringOffset");
    Address offset = value("gHotSpotVMStructEntryOffsetOffset");
    Address address = value("gHotSpotVMStructEntryAddressOffset");
    if (!entry || !stride) return false;
    for (int i = 0; i < 20000; i++, entry += stride) {
        Address name = process.pointer(entry + fieldName);
        if (!name) break;
        bool global = process.read<std::int32_t>(entry + isStatic).value_or(0) != 0;
        fields[process.readString(process.pointer(entry + typeName)) + "::" + process.readString(name)] = {
            process.pointer(entry + offset),
            global ? process.pointer(entry + address) : 0,
            process.readString(process.pointer(entry + type)),
        };
    }

    entry = value("gHotSpotVMTypes");
    stride = value("gHotSpotVMTypeEntryArrayStride");
    typeName = value("gHotSpotVMTypeEntryTypeNameOffset");
    offset = value("gHotSpotVMTypeEntrySizeOffset");
    if (!entry || !stride) return false;
    for (int i = 0; i < 20000; i++, entry += stride) {
        Address name = process.pointer(entry + typeName);
        if (!name) break;
        types[process.readString(name)] = process.pointer(entry + offset);
    }
    return true;
}

Address HotSpot::field(const char* name) const {
    auto found = fields.find(name);
    if (found == fields.end()) {
        missing = true;
        return 0;
    }
    return found->second.offset;
}

Address HotSpot::global(const char* name) const {
    auto found = fields.find(name);
    if (found == fields.end() || !found->second.address) {
        missing = true;
        return 0;
    }
    return found->second.address;
}

std::size_t HotSpot::size(const char* type) const {
    auto found = types.find(type);
    if (found == types.end()) {
        missing = true;
        return 0;
    }
    return found->second;
}

std::optional<bool> HotSpot::flag(std::string_view name) const {
    std::string type = has("JVMFlag::flags") ? "JVMFlag" : "Flag";
    Address flags = process.pointer(global((type + "::flags").c_str()));
    std::size_t count = process.pointer(global((type + "::numFlags").c_str()));
    std::size_t stride = size(type.c_str());
    if (!flags || !stride) return std::nullopt;
    for (std::size_t i = 0; i < std::min<std::size_t>(count, 5000); i++) {
        Address entry = flags + i * stride;
        Address text = process.pointer(entry + field((type + "::_name").c_str()));
        if (!text || process.readString(text) != name) continue;
        auto value = process.read<std::uint8_t>(process.pointer(entry + field((type + "::_addr").c_str())));
        return value ? std::optional(*value != 0) : std::nullopt;
    }
    return std::nullopt;
}

std::string HotSpot::symbol(Address address) const {
    auto length = process.read<std::uint16_t>(address + field("Symbol::_length"));
    if (!length || *length > 512) return {};
    std::string text(*length, '\0');
    return process.read(address + field("Symbol::_body"), text.data(), text.size()) ? text : std::string();
}

void HotSpot::forEachClass(const std::function<void(const std::string& name, Address klass)>& action) const {
    Address name = field("Klass::_name");
    if (!has("SystemDictionary::_dictionary")) {
        Address link = field("Klass::_next_link");
        Address data = process.pointer(global("ClassLoaderDataGraph::_head"));
        for (int i = 0; data && i < 100000; i++) {
            Address klass = process.pointer(data + field("ClassLoaderData::_klasses"));
            for (int j = 0; klass && j < 1000000; j++) {
                action(symbol(process.pointer(klass + name)), klass);
                klass = process.pointer(klass + link);
            }
            data = process.pointer(data + field("ClassLoaderData::_next"));
        }
        return;
    }

    Address dictionary = process.pointer(global("SystemDictionary::_dictionary"));
    int count = process.read<int>(dictionary + field(join(TABLE, "_table_size").c_str())).value_or(0);
    Address buckets = process.pointer(dictionary + field(join(TABLE, "_buckets").c_str()));
    if (!dictionary || !buckets || count <= 0 || count > 1 << 20) return;
    std::size_t stride = size(BUCKET);
    Address first = field(join(BUCKET, "_entry").c_str());
    Address next = field(join(ENTRY, "_next").c_str());
    Address literal = field("IntptrHashtableEntry::_literal");
    for (int i = 0; i < count; i++) {
        Address entry = process.pointer(buckets + i * stride + first);
        for (int depth = 0; entry && depth < 4096; depth++) {
            Address klass = process.pointer(entry + literal);
            action(symbol(process.pointer(klass + name)), klass);
            // The lowest bit marks shared entries
            entry = process.pointer(entry + next) & ~Address(1);
        }
    }
}

std::vector<HotSpot::JavaField> HotSpot::javaFields(Address klass) const {
    std::vector<JavaField> result;
    Address constants = process.pointer(klass + field("InstanceKlass::_constants")) + size("ConstantPool");
    auto text = [&](std::uint32_t index) {
        return symbol(process.pointer(constants + index * sizeof(Address)));
    };

    if (!has("InstanceKlass::_fieldinfo_stream")) {
        Address array = process.pointer(klass + field("InstanceKlass::_fields"));
        int count = process.read<std::uint16_t>(klass + field("InstanceKlass::_java_fields_count")).value_or(0);
        // Array<u2> stores its elements right after the int length
        std::vector<std::uint16_t> data(count * FIELD_SLOTS);
        if (!array || data.empty() || !process.read(array + sizeof(std::int32_t), data.data(), data.size() * sizeof(std::uint16_t))) return result;
        for (int i = 0; i < count; i++) {
            const std::uint16_t* slot = &data[i * FIELD_SLOTS];
            // The low 2 bits are a tag, where 1 means the offset is final
            std::uint32_t packed = slot[4] | static_cast<std::uint32_t>(slot[5]) << 16;
            if ((packed & 3) == 1) result.push_back({text(slot[1]), text(slot[2]), packed >> 2});
        }
        return result;
    }

    // Since Java 21, field info is a variable-length stream
    Address array = process.pointer(klass + field("InstanceKlass::_fieldinfo_stream"));
    int length = array ? process.read<int>(array).value_or(0) : 0;
    if (length <= 0 || length > 1 << 20) return result;
    std::vector<std::uint8_t> data(length);
    if (!process.read(array + sizeof(std::int32_t), data.data(), data.size())) return result;
    std::size_t position = 0;
    auto count = readUnsigned5(data, position);
    readUnsigned5(data, position);
    for (std::uint32_t i = 0; count && i < *count; i++) {
        auto name = readUnsigned5(data, position);
        auto descriptor = readUnsigned5(data, position);
        auto offset = readUnsigned5(data, position);
        auto access = readUnsigned5(data, position);
        auto flags = readUnsigned5(data, position);
        if (!name || !descriptor || !offset || !access || !flags) break;
        // Initial value, generic signature and contended group only follow if present
        for (int bit : {0, 2, 4}) {
            if (*flags & 1U << bit) readUnsigned5(data, position);
        }
        result.push_back({text(*name), text(*descriptor), *offset});
    }
    return result;
}

std::optional<std::uint32_t> HotSpot::fieldOffset(Address klass, std::string_view name, std::string_view descriptor) const {
    for (const JavaField& field : javaFields(klass)) {
        if (field.name == name && (descriptor == "L" || descriptor == "[" ? field.descriptor.starts_with(descriptor) : field.descriptor == descriptor)) return field.offset;
    }
    return std::nullopt;
}

std::string HotSpot::fieldDescriptor(Address klass, std::string_view name) const {
    for (const JavaField& field : javaFields(klass)) {
        if (field.name == name) return field.descriptor;
    }
    return {};
}

Address HotSpot::loader(Address klass) const {
    return has("Klass::_class_loader_data") ? process.pointer(klass + field("Klass::_class_loader_data")) : 0;
}

bool HotSpot::instanceOf(Address object, Address klass) const {
    Address current = klassOf(object);
    for (int depth = 0; current && depth < 32; depth++) {
        if (current == klass) return true;
        current = process.pointer(current + field("Klass::_super"));
    }
    return false;
}

Address HotSpot::mirror(Address klass) const {
    Address value = process.pointer(klass + field("Klass::_java_mirror"));
    return handleMirror && value ? process.pointer(value) : value;
}

Address HotSpot::reference(Address address) const {
    if (!compressedOops) return process.pointer(address);
    std::uint32_t narrow = process.read<std::uint32_t>(address).value_or(0);
    return narrow ? oopBase + (static_cast<Address>(narrow) << oopShift) : 0;
}

Address HotSpot::lengthOffset() const {
    return compactHeaders ? 8 : compressedKlasses ? 12 : 16;
}

int HotSpot::arrayLength(Address array) const {
    return array ? process.read<std::int32_t>(array + lengthOffset()).value_or(0) : 0;
}

Address HotSpot::arrayData(Address array, std::size_t elementSize) const {
    // The length follows the header, and elements are aligned to their own size
    Address first = compressedKlasses || compactHeaders ? lengthOffset() + sizeof(std::int32_t) : 24;
    return array + (first + elementSize - 1) / elementSize * elementSize;
}

Address HotSpot::element(Address array, int index) const {
    std::size_t stride = compressedOops ? sizeof(std::uint32_t) : sizeof(Address);
    return index >= 0 && index < arrayLength(array) ? reference(arrayData(array, stride) + index * stride) : 0;
}

Address HotSpot::klassOf(Address object) const {
    if (!object) return 0;
    if (compactHeaders) {
        Address narrow = process.pointer(object) >> COMPACT_KLASS_SHIFT;
        return narrow ? klassBase + (narrow << klassShift) : 0;
    }
    if (!compressedKlasses) return process.pointer(object + sizeof(Address));
    std::uint32_t narrow = process.read<std::uint32_t>(object + sizeof(Address)).value_or(0);
    return narrow ? klassBase + (static_cast<Address>(narrow) << klassShift) : 0;
}

bool HotSpot::collecting() const {
    Address heap = process.pointer(global("Universe::_collectedHeap"));
    return process.read<std::uint8_t>(heap + field(activeField.c_str())).value_or(1) != 0;
}
