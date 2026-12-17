# EBBR FF-A Version Compatibility Application

`FfaComplianceTest.efi` is a standalone AArch64 UEFI application for the FF-A
version requirement in EBBR 2.4.0, section 3.2.2. When privileged or secure
firmware implements FF-A, it must support a callee version compatible with caller
1.2. Compatibility requires **major version 1 and minor version at least 2**;
version 2.0 does not satisfy this requirement. This application checks version
compatibility and selected discovery behaviour. It does not establish complete
FF-A specification conformance.

The component under test is the privileged or secure firmware reached through
the FF-A ABI. The application works in a UEFI environment provided by U-Boot,
EDK II, or another implementation.

## Platform and caller context

The platform must expose a valid FDT through the UEFI configuration table
`gFdtTableGuid`. An enabled PSCI-compatible node must have a terminated `method`
property equal to `smc` or `hvc`. Supported compatible strings are `arm,psci-1.0`,
`arm,psci-0.2`, and `arm,psci`. Nodes disabled by their own status or an ancestor
are ignored. Missing or malformed methods, malformed FDT headers, and multiple
enabled PSCI nodes produce INCONCLUSIVE without issuing an FF-A call.

The application uses the PSCI method as its conduit selection input. It permits
SMC at EL1 or EL2 and HVC only at EL1. An HVC method at EL2 produces INCONCLUSIVE;
it never tries both instructions. Physical FF-A instances support SMC, while
virtual FF-A instances can support SMC or HVC. The PSCI method and current EL do
not prove that the corresponding FF-A instance is present or accessible. A
virtual instance's response describes that instance, not necessarily the
underlying physical instance.

## Discovery and test flow

1. `FfaComplianceTestConduit.c` retrieves and validates the FDT, locates the
   enabled PSCI node, validates its method and checks the current exception level.
2. Its invocation helper zeroes the selected EDK II SMC or HVC argument structure
   and issues `FFA_VERSION(1.2)` (`w0 = 0x84000063`, `w1 = 0x00010002`). This ABI
   uses the SMC32/HVC32 register convention. The libraries marshal `w0` through
   `w7`; the application does not assume an 18-register structure layout.
3. `FfaComplianceTestDiscovery.c` records presence independently from
   compatibility. A well-formed version is positive evidence of FF-A presence.
   `NOT_SUPPORTED` alone leaves presence unknown: FF-A may be absent,
   inaccessible, or only support an incompatible version.
4. `FfaComplianceTestVersionCheck.c` validates the response and applies equal
   major and minimum minor version comparisons.
5. `FfaComplianceTestMain.c` aggregates PASSED, FAILED and INCONCLUSIVE and prints
   a stable `FFA_REASON` alongside the result.

The application makes a single `FFA_VERSION(1.2)` call per run.

When `FFA_VERSION` returns `NOT_SUPPORTED`, FF-A detection is considered
inconclusive. The application issues a warning, assumes that FF-A is not
implemented, and skips further FF-A compliance tests.

Firmware is recommended to return its supported FF-A version even when it is
incompatible with the requested caller version.

A future enhancement may introduce a configurable FF-A implementation status
(`yes`/`no`/`auto`) to override automatic detection.

A valid version confirms FF-A presence. `NOT_SUPPORTED` and a missing FF-A node
do not establish absence. The current backend relies solely on the version
response. `VERSION_NOT_SUPPORTED` and `IMPLEMENTATION_ABSENT` are retained as
future extensions and cannot be emitted by the current discovery backend.
They require independent evidence for the same instance and caller context.

| Evidence or response | Result | EFI status | `FFA_REASON` |
| --- | --- | --- | --- |
| FF-A 1.2 or 1.3 (any valid 1.x, x >= 2) | PASSED | `EFI_SUCCESS` | `COMPATIBLE_VERSION` |
| FF-A 1.0 or 1.1 | FAILED | `EFI_INCOMPATIBLE_VERSION` | `INCOMPATIBLE_MINOR_VERSION` |
| FF-A 2.0 or any different major | FAILED | `EFI_INCOMPATIBLE_VERSION` | `INCOMPATIBLE_MAJOR_VERSION` |
| `DENIED` (unexpected for `FFA_VERSION`) | FAILED | `EFI_ACCESS_DENIED` | `ACCESS_DENIED` |
| Malformed version, including bit 31 set or major zero | FAILED | `EFI_COMPROMISED_DATA` | `INVALID_RESPONSE` |
| Independently confirmed present, `NOT_SUPPORTED` (future extension) | FAILED | `EFI_INCOMPATIBLE_VERSION` | `VERSION_NOT_SUPPORTED` |
| Presence unknown, `NOT_SUPPORTED` | INCONCLUSIVE | `EFI_NOT_READY` | `IMPLEMENTATION_NOT_CONFIRMED` |
| Independently confirmed absent (future extension; not applicable) | INCONCLUSIVE | `EFI_NOT_READY` | `IMPLEMENTATION_ABSENT` |
| FDT missing from UEFI configuration table | INCONCLUSIVE | `EFI_NOT_READY` | `FDT_NOT_AVAILABLE` |
| Invalid FDT, missing PSCI node, invalid/ambiguous method | INCONCLUSIVE | `EFI_NOT_READY` | `CONDUIT_UNAVAILABLE` |
| Unsuitable execution level | INCONCLUSIVE | `EFI_NOT_READY` | `EXCEPTION_LEVEL_UNSUITABLE` |

An unavailable conduit is a discovery problem rather than an FF-A compliance
failure. `DENIED` is not a defined `FFA_VERSION` response and is a failure when
issued in a valid caller context. INCONCLUSIVE requires partner investigation
and must not count as PASSED, including when the requirement is not applicable.

## Build

The application is included in the EBBR standalone build. From `ebbr/scripts`:

```bash
./build-scripts/get_ebbr_source.sh
./build-scripts/build_ebbr.sh
```

To build only this application, initialize the EDK II build environment, include
the BBR repository root in `PACKAGES_PATH`, and run:

```bash
export PACKAGES_PATH="${WORKSPACE}:/absolute/path/to/bbr-acs"
export GCC5_AARCH64_PREFIX=aarch64-linux-gnu-
build -a AARCH64 -b DEBUG -t GCC5 \
    -p ebbr/uefi_app/FfaComplianceTest/FfaComplianceTest.dsc
```

The DSC and INF include `ArmSmcLib`, `ArmHvcLib`, `ArmLib` (current EL), `FdtLib`,
`BaseLib`, UEFI configuration table access, and `gFdtTableGuid`. The build output is:

```text
ebbr/scripts/edk2/Build/FfaComplianceTest/Default/DEBUG_GCC5/AARCH64/FfaComplianceTest.efi
```

Release builds use `RELEASE_GCC5`. The full SystemReady (`F`) build signs the
application with the configured test keys.

## Run and collect results

Launch the application from a UEFI boot manager or the UEFI Shell:

```text
Shell> fs0:
FS0:\> FfaComplianceTest.efi
```

The application takes no arguments and prints to the UEFI console. It also
writes byte-oriented text to
`\acs_results_template\acs_results\uefi_dump\FfaComplianceTest.log`.
If that path is missing, it reports the fallback on the console and opens
`FfaComplianceTest.log` in the current working directory. It does not create the
preferred directory. If the log cannot be opened or a write fails, the checks
continue with console output; logging errors do not change the compliance result.

Example result:

```text
[PASSED] FFA001: Firmware version 1.2 is compatible with caller 1.2.
FFA_REASON: COMPATIBLE_VERSION

Tests passed: 1; failed: 0; inconclusive: 0
FFA_RESULT: PASSED
```

Only `EFI_SUCCESS` from a check counts as PASSED; unexpected EFI warning statuses count as INCONCLUSIVE. Any failure takes precedence over inconclusive checks. With no failures, an inconclusive check or no passed checks yields `EFI_NOT_READY`. Only an overall PASSED returns
`EFI_SUCCESS`. Collectors must preserve FAILED and INCONCLUSIVE; missing logs or summaries must not count as PASSED.

## References

- [EBBR 2.4.0 privileged or secure firmware requirements](https://github.com/ARM-software/ebbr/blob/v2.4.0/source/chapter3-secureworld.rst)
- [Arm Firmware Framework for Arm A-profile, DEN0077A](https://documentation-service.arm.com/static/66aa53910469d5197d40b78d), sections 13.2.1 and 13.2.2
- [PSCI Device Tree binding](https://github.com/torvalds/linux/blob/master/Documentation/devicetree/bindings/arm/psci.yaml)
