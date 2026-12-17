/** @file

  Header file for the EBBR FF-A compliance application.

  Copyright (c) 2026, Arm Ltd. All rights reserved.<BR>

  This program and the accompanying materials are licensed and made available
  under the terms and conditions of the BSD License which accompanies this
  distribution.  The full text of the license may be found at
  http://opensource.org/licenses/bsd-license.php

  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.

**/

#ifndef FFA_COMPLIANCE_TEST_H_
#define FFA_COMPLIANCE_TEST_H_

#include <Uefi.h>
#include <IndustryStandard/ArmFfaSvc.h>

#define FFA_REQUIRED_CALLER_VERSION  ARM_FFA_CREATE_VERSION (1, 2)

#define FFA_LOG_PATH           L"\\acs_results_template\\acs_results\\uefi_dump\\FfaComplianceTest.log"
#define FFA_LOG_FALLBACK_PATH  L"FfaComplianceTest.log"

typedef enum {
  FfaConduitNone,
  FfaConduitSmc,
  FfaConduitHvc
} FFA_CONDUIT;

typedef enum {
  FfaPresenceUnknown,
  FfaPresent,
  // Future extension: requires authoritative evidence for this FF-A instance.
  // FfaDiscover() currently never assigns this state.
  FfaNotImplemented
} FFA_PRESENCE;

typedef enum {
  FfaVersionCompatible,
  FfaIncompatibleMajorVersion,
  FfaIncompatibleMinorVersion,
  // Future extension: independently confirmed presence with NOT_SUPPORTED.
  // Unreachable through the current FfaDiscover() implementation.
  FfaVersionNotSupported,
  FfaImplementationNotConfirmed,
  // Future extension: depends on independently confirmed FfaNotImplemented.
  // Unreachable through the current FfaDiscover() implementation.
  FfaImplementationAbsent,
  FfaAccessDenied,
  FfaInvalidResponse,
  FfaFdtNotAvailable,
  FfaConduitUnavailable,
  FfaExceptionLevelUnsuitable
} FFA_RESULT_REASON;

typedef struct {
  FFA_PRESENCE    Presence;
  FFA_CONDUIT     Conduit;
  UINT32          Version;
} FFA_DISCOVERY_INFO;

/** Writes a formatted message to the UEFI console and the log, if available. **/
VOID
FfaComplianceTestLog (
  IN CONST CHAR16  *Format,
  ...
  );

/**
  Selects the conduit from an enabled PSCI node in the UEFI FDT.

  Checks invocation prerequisites only. It does not establish FF-A instance
  accessibility or whether the firmware has finalized version negotiation.

  @param[out] Conduit  Selected conduit, or FfaConduitNone on error.
  @param[out] Reason   Discovery reason if the conduit is unavailable.

  @retval EFI_SUCCESS    A conduit appropriate for the current EL was found.
  @retval EFI_NOT_READY  FDT, method, or current exception level is unsuitable.
**/
EFI_STATUS
FfaGetConduit (
  OUT FFA_CONDUIT        *Conduit,
  OUT FFA_RESULT_REASON  *Reason
  );

/**
  Issues only FFA_VERSION through the selected conduit.

  @param[in]  Conduit        Conduit selected from the platform description.
  @param[in]  CallerVersion  Encoded caller version.
  @param[out] Version        Raw w0 response, including FF-A error codes.

  @retval EFI_SUCCESS            The call completed; Version must be decoded.
  @retval EFI_UNSUPPORTED        Conduit is not SMC or HVC.
  @retval EFI_NOT_READY          Current exception level is unsuitable.
  @retval EFI_INVALID_PARAMETER  Version is NULL.
**/
EFI_STATUS
FfaInvokeVersion (
  IN  FFA_CONDUIT  Conduit,
  IN  UINT32       CallerVersion,
  OUT UINT32       *Version
  );

/**
  Discovers FF-A using one FFA_VERSION(1.2) call in the current caller context.

  A valid version provides positive presence evidence. NOT_SUPPORTED cannot
  establish absence. No other FF-A ABI or lower-version retry is issued.
  The caller's inherited negotiation state and the target instance's identity
  are not verified. FfaNotImplemented and the two independent-evidence result
  classifications remain future extensions pending an authoritative source.

  @param[out] Discovery  Presence, conduit and raw version response.
  @param[out] Reason     Reason if discovery is unavailable.

  @retval EFI_SUCCESS    A response is available for compliance validation.
  @retval EFI_NOT_READY  Discovery is unavailable from this context.
**/
EFI_STATUS
FfaDiscover (
  OUT FFA_DISCOVERY_INFO  *Discovery,
  OUT FFA_RESULT_REASON   *Reason
  );

/** Returns TRUE for matching major versions and a sufficient callee minor. **/
BOOLEAN
FfaIsVersionCompatible (
  IN UINT32  CallerVersion,
  IN UINT32  CalleeVersion
  );

/**
  Classifies discovery evidence separately from version compatibility.

  The current FfaDiscover() backend cannot produce FfaNotImplemented or a
  confirmed-present NOT_SUPPORTED response. Those classifications are retained
  for a future instance-specific discovery source, not as current coverage.

  @param[in]  Discovery  Evidence for the FF-A instance under test.
  @param[out] Reason     Machine-readable reason for this result.

  @retval EFI_SUCCESS               Compatible with caller version 1.2.
  @retval EFI_NOT_READY             Applicability could not be established.
  @retval EFI_INCOMPATIBLE_VERSION  Incompatible or confirmed unsupported.
  @retval EFI_ACCESS_DENIED         Unexpected DENIED response.
  @retval EFI_COMPROMISED_DATA      Malformed version response.
**/
EFI_STATUS
FfaValidateVersion (
  IN  CONST FFA_DISCOVERY_INFO  *Discovery,
  OUT FFA_RESULT_REASON         *Reason
  );

/** Discovers and checks compatibility; returns the statuses documented above. **/
EFI_STATUS
EFIAPI
FfaComplianceTestVersionCheck (
  OUT FFA_RESULT_REASON  *Reason
  );

/**
  Runs the standalone FF-A compliance application without arguments.

  @param[in] ImageHandle  The application's image handle.
  @param[in] SystemTable  The UEFI system table.

  @retval EFI_SUCCESS    At least one PASSED, no FAILED or INCONCLUSIVE.
  @retval EFI_NOT_READY  No checks failed, but a result was inconclusive.
  @return                The first compliance check failure, if any.
**/
EFI_STATUS
EFIAPI
FfaComplianceTestMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  );

#endif // FFA_COMPLIANCE_TEST_H_
