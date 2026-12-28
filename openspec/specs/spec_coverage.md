# Openspec Coverage Report

**Total Score: 98.08 / 100**

---

## Code to Spec Coverage: 38.08 / 40
  - Reference Coverage:  18.46 / 20
    - Covered via spec 'Covered Code' sections: 180 method(s)
    - Additionally covered via '// Spec:' comments: 0 method(s)
  - Spec Existence:      10.00 / 10
  - Spec Completeness:   5.00 / 5  (1/1 specs have all required sections)
  - No Orphaned Code:    4.62 / 5

### Spec Completeness Detail
  - ✓ `openspec/specs/hdmicec/spec.md`: all required sections present

## Architecture HLA Specification: 10 / 10
  - Presence of HLA Spec:             3 / 3
  - Clarity of Architecture Diagrams: 3 / 3
  - Component/Module Mapping:         2 / 2
  - Traceability to Code:             2 / 2

## Performance Specification: 10 / 10
  - Presence of Performance Spec:  3 / 3
  - Defined Performance Metrics:   3 / 3
  - Test Coverage for Performance: 2 / 2
  - Results & Validation:          2 / 2

## External Interface Specification: 10 / 10
  - Presence of Interface Spec:  3 / 3
  - Defined Inputs/Outputs:      3 / 3
  - Documentation Completeness:  2 / 2
  - Validation/Examples:         2 / 2

## Security Specification: 10 / 10
  - Presence of Security Spec: 3 / 3
  - Threat Model/Analysis:     3 / 3
  - Security Requirements:     2 / 2
  - Validation/Testing:        2 / 2

## Versioning & Compatibility: 10 / 10
  - Presence of Versioning Spec:    3 / 3
  - Versioning Scheme Defined:      3 / 3
  - Backward/Forward Compatibility: 2 / 2
  - Migration/Upgrade Path:         2 / 2

## Conformance Testing Automation and Validation: 10 / 10
  - Presence of Conformance Tests: 3 / 3
  - Test Coverage:                 3 / 3
  - Test Documentation:            2 / 2
  - Validation Results:            2 / 2

---

## Orphaned Code Methods (not covered by any spec) — 15 total
- `ccec/src/MessageDecoder.cpp`: `header`
- `ccec/src/Connection.cpp`: `header`
- `ccec/src/CECFrame.cpp`: `std::out_of_range`
- `ccec/src/DriverImpl.cpp`: `if`
- `ccec/src/DriverImpl.cpp`: `header`
- `ccec/src/DriverImpl.cpp`: `lock_`
- `ccec/src/factoryImpl/HDMICecAidlHAL.cpp`: `message`
- `ccec/src/factoryImpl/HDMICecAidlHAL.cpp`: `mutableMessage`
- `ccec/src/factoryImpl/HDMICecAidlHAL.cpp`: `mAidlHal`
- `ccec/src/factoryImpl/HDMICecAidlHAL.cpp`: `lock_`
- `ccec/src/factoryImpl/HDMICecAidlHAL.cpp`: `android::binder::Status::ok`
- `ccec/include/ccec/Operands.hpp`: `if`
- `osal/src/Mutex.cpp`: `temp`
- `osal/include/osal/EventQueue.hpp`: `lock_`
- `osal/include/osal/EventQueue.hpp`: `ET`
