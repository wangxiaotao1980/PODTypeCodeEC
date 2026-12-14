cmake_minimum_required(VERSION 3.28.3)

project(PODTypeCodeEC CXX)

set(Boost_NO_WARN_NEW_VERSIONS 1)


set(CMAKE_CXX_STANDARD 20)

find_package(GTest REQUIRED)
find_package(benchmark REQUIRED)

set(PODCodeECUnitTest_SRC
        unittest/ArrayTraitsTest.cpp
        unittest/BuiltinTypeCodecTest.cpp
        unittest/ByteSwapIntegralTest.cpp
        unittest/ConvertEndianInplaceTest.cpp
        unittest/FeildUnionTest.cpp
        unittest/Field8BitsPackTest.cpp
        unittest/FieldEnumTest.cpp
        unittest/FieldFloatTest.cpp
        unittest/FieldIntegerTest.cpp
        unittest/FieldNestedTest.cpp
        unittest/FieldPaddingTest.cpp
        unittest/FixedArrayFieldTest.cpp
        unittest/FixedBytesFieldTest.cpp
        unittest/FloatBitsTraitsTest.cpp
        unittest/IsFixedArrayTest.cpp
        unittest/IsVariableArrayFieldTest.cpp
        unittest/MemberTraitsTest.cpp
        unittest/PODCodeECUnitTest.Main.cpp
        unittest/ReadIntegralTest.cpp
        unittest/StructTypeCodecTest.cpp
        unittest/UniteTestCodeECForFlexibleArrayInteger.cpp
        unittest/UniteTestCodeECForFlexibleArrayStruct.cpp
        unittest/UniteTestCodeECForIP.cpp
        unittest/UniteTestCodeECForTCP8Bits.cpp
        unittest/UnitTestCodeECForEnum.cpp
        unittest/UnitTestCodeECForFixedArrayEnum.cpp
        unittest/UnitTestCodeECForFixedArrayFloat.cpp
        unittest/UnitTestCodeECForFixedArrayInteger.cpp
        unittest/UnitTestCodeECForFixedArrayStruct.cpp
        unittest/UnitTestCodeECForFixedBytesField.cpp
        unittest/UnitTestCodeECForFloat.cpp
        unittest/UnitTestCodeECForInteger.cpp
        unittest/UnitTestCodeECForIntegerWithAlign.cpp
        unittest/UnitTestCodeECForMarket.cpp
        unittest/UnitTestCodeECForNested.cpp
        unittest/UnitTestCodeECForUnionBuiltin.cpp
        unittest/UnitTestCodeECForUnionStruct.cpp
        unittest/VariableArrayFieldTest.cpp
        unittest/WireHasBytesTest.cpp
        unittest/WriteIntegralTest.cpp
)

add_executable(PODCodeECUnitTest ${PODCodeECUnitTest_SRC})
target_link_libraries(PODCodeECUnitTest PRIVATE GTest::gmock)
target_include_directories(PODCodeECUnitTest PRIVATE include)
target_compile_definitions(PODCodeECUnitTest PRIVATE WIRE_DISABLE_RUNTIME_BOUNDS_CHECK)

set(PODCodeECBenchMark_SRC
        benchmark/MarketBenchMark.cpp
        benchmark/PodCodeECBenchMark.Main.cpp
)

add_executable(PODCodeECBenchMark ${PODCodeECBenchMark_SRC})
target_link_libraries(PODCodeECBenchMark PRIVATE benchmark::benchmark)
target_include_directories(PODCodeECBenchMark PRIVATE include)
target_compile_definitions(PODCodeECBenchMark PRIVATE WIRE_DISABLE_RUNTIME_BOUNDS_CHECK)
