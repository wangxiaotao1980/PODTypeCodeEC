cmake_minimum_required(VERSION 3.28.3)

project(PODTypeCodeEC CXX)

set(Boost_NO_WARN_NEW_VERSIONS 1)


set(CMAKE_CXX_STANDARD 20)

find_package(GTest REQUIRED)
find_package(benchmark REQUIRED)

set(PODCodeECUnitTest_SRC
        unittest/PODCodeECUnitTest.Main.cpp
        unittest/BuiltinTypeCodecTest.cpp
        unittest/CodeECForBuiltinIntegral.cpp
        unittest/CodeECForEnum.cpp
        unittest/CodeECForFixedArrayEnum.cpp
        unittest/CodeECForFixedArrayFloat.cpp
        unittest/CodeECForFixedArrayInteger.cpp
        unittest/CodeECForFixedArrayStruct.cpp
        unittest/CodeECForFixedBytesField.cpp
        unittest/CodeECForFlexibleArrayInteger.cpp
        unittest/CodeECForFlexibleArrayStruct.cpp
        unittest/CodeECForIntegerWithPadding.cpp
        unittest/CodeECForMarket.cpp
        unittest/CodeECForNested.cpp
        unittest/CodeECForTCP8Bits.cpp
        unittest/CodeECForUnionBuiltin.cpp
        unittest/CodeECForUnionStruct.cpp
        unittest/Field8BitsPackTest.cpp
        unittest/FieldBuiltinTypeForArrayFloatTest.cpp
        unittest/FieldBuiltinTypeForArrayIntegerTest.cpp
        unittest/FieldBuiltinTypeForEnumTest.cpp
        unittest/FieldBuiltinTypeForFloatTest.cpp
        unittest/FieldBuiltInTypeForIntegerTest.cpp
        unittest/FieldBuiltinTypeForVariableArrayTest.cpp
        unittest/FieldStructNestedTest.cpp
        unittest/FieldUnionCaseForBuiltinTest.cpp
        unittest/FieldUnionCaseForStructTest.cpp
        unittest/StructTypeCodecTest.cpp
        unittest/TraitAndConceptTest.cpp
)

add_executable(PODCodeECUnitTest ${PODCodeECUnitTest_SRC})
target_link_libraries(PODCodeECUnitTest PRIVATE GTest::gmock)
target_include_directories(PODCodeECUnitTest PRIVATE include)
target_compile_definitions(PODCodeECUnitTest PRIVATE WIRE_DISABLE_RUNTIME_BOUNDS_CHECK)

set(PODCodeECBenchMark_SRC
        benchmark/ArrayBenchMark.cpp
        benchmark/BitsPackBenchMark.cpp
        benchmark/HeaderStructBenchMark.cpp
        benchmark/MarketBenchMark.cpp
        benchmark/NestedStructBenchMark.cpp
        benchmark/PodCodeECBenchMark.Main.cpp
        benchmark/TaggedBenchMark.cpp
)

add_executable(PODCodeECBenchMark ${PODCodeECBenchMark_SRC})
target_link_libraries(PODCodeECBenchMark PRIVATE benchmark::benchmark)
target_include_directories(PODCodeECBenchMark PRIVATE include)
target_compile_definitions(PODCodeECBenchMark PRIVATE WIRE_DISABLE_RUNTIME_BOUNDS_CHECK)
