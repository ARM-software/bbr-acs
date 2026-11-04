/** @file

  Copyright (c) 2026, Arm Ltd. All rights reserved.<BR>

  This program and the accompanying materials are licensed and made available
  under the terms and conditions of the BSD License which accompanies this
  distribution.  The full text of the license may be found at
  http://opensource.org/licenses/bsd-license.php

  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.

**/

#include "FfaComplianceTest.h"

BOOLEAN
FfaIsVersionCompatible (
  IN UINT32  CallerVersion,
  IN UINT32  CalleeVersion
  )
{
  // DEN0077A section 13.2.1: equal major, callee minor >= caller minor.
  return (BOOLEAN)((ARM_FFA_MAJOR_VERSION_GET (CallerVersion) ==
                    ARM_FFA_MAJOR_VERSION_GET (CalleeVersion)) &&
                   (ARM_FFA_MINOR_VERSION_GET (CalleeVersion) >=
                    ARM_FFA_MINOR_VERSION_GET (CallerVersion)));
}

EFI_STATUS
FfaValidateVersion (
  IN  CONST FFA_DISCOVERY_INFO  *Discovery,
  OUT FFA_RESULT_REASON         *Reason
  )
{
  UINT32  Version;

  // Future extension: only an independent, instance-specific discovery source
  // can supply this state. The current FfaDiscover() backend never does.
  if (Discovery->Presence == FfaNotImplemented) {
    *Reason = FfaImplementationAbsent;
    return EFI_NOT_READY;
  }

  Version = Discovery->Version;
  if (Version == (UINT32)ARM_FFA_RET_NOT_SUPPORTED) {
    // Future extension: the current backend cannot confirm presence when
    // FFA_VERSION returns NOT_SUPPORTED. Preserve that ambiguity below.
    if (Discovery->Presence == FfaPresent) {
      *Reason = FfaVersionNotSupported;
      return EFI_INCOMPATIBLE_VERSION;
    }

    *Reason = FfaImplementationNotConfirmed;
    return EFI_NOT_READY;
  }

  if (Version == (UINT32)ARM_FFA_RET_DENIED) {
    *Reason = FfaAccessDenied;
    return EFI_ACCESS_DENIED;
  }

  if (((Version & BIT31) != 0) || (ARM_FFA_MAJOR_VERSION_GET (Version) == 0)) {
    *Reason = FfaInvalidResponse;
    return EFI_COMPROMISED_DATA;
  }

  if (!FfaIsVersionCompatible (FFA_REQUIRED_CALLER_VERSION, Version)) {
    *Reason = (ARM_FFA_MAJOR_VERSION_GET (Version) !=
               ARM_FFA_MAJOR_VERSION_GET (FFA_REQUIRED_CALLER_VERSION)) ?
              FfaIncompatibleMajorVersion : FfaIncompatibleMinorVersion;
    return EFI_INCOMPATIBLE_VERSION;
  }

  *Reason = FfaVersionCompatible;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
FfaComplianceTestVersionCheck (
  OUT FFA_RESULT_REASON  *Reason
  )
{
  EFI_STATUS          Status;
  FFA_DISCOVERY_INFO  Discovery;
  CONST CHAR16        *Message;

  FfaComplianceTestLog (L"Checking firmware compatibility with FF-A caller 1.2.\n");
  Status = FfaDiscover (&Discovery, Reason);
  if (!EFI_ERROR (Status)) {
    FfaComplianceTestLog (
      L"  FFA_VERSION response: 0x%08x.\n",
      Discovery.Version
      );
    Status = FfaValidateVersion (&Discovery, Reason);
  }

  if (Status == EFI_SUCCESS) {
    FfaComplianceTestLog (
      L"[PASSED] FFA001: Firmware version %u.%u is compatible with caller 1.2.\n",
      ARM_FFA_MAJOR_VERSION_GET (Discovery.Version),
      ARM_FFA_MINOR_VERSION_GET (Discovery.Version)
      );
  } else {
    switch (*Reason) {
      case FfaIncompatibleMajorVersion:
        Message = L"Incompatible FF-A major version for caller 1.2.";
        break;
      case FfaIncompatibleMinorVersion:
        Message = L"FF-A minor version is below the required 1.2.";
        break;
      case FfaVersionNotSupported:
        Message = L"FF-A is present but caller version 1.2 is unsupported.";
        break;
      case FfaAccessDenied:
        Message = L"Firmware returned an unexpected DENIED response to FFA_VERSION.";
        break;
      case FfaInvalidResponse:
        Message = L"Firmware returned a malformed FF-A version response.";
        break;
      case FfaImplementationAbsent:
        Message = L"FF-A is independently confirmed absent; requirement is not applicable.";
        break;
      case FfaFdtNotAvailable:
        Message = L"FDT is not available to determine the FF-A conduit.";
        break;
      case FfaConduitUnavailable:
        Message = L"Unable to determine a valid FF-A conduit.";
        break;
      case FfaExceptionLevelUnsuitable:
        Message = L"Current execution level is unsuitable for the selected conduit.";
        break;
      case FfaImplementationNotConfirmed:
        Message = L"NOT_SUPPORTED: FF-A detection is inconclusive.";
        FfaComplianceTestLog (
          L"[WARNING] Assuming FF-A is not implemented due to "
          L"inconclusive detection.\n"
          L"Firmware is recommended to return its supported "
          L"FF-A version even when incompatible with the requested version.\n"
          );
        break;
      default:
        Message = L"Unable to determine FF-A version compatibility.";
        break;
    }

    FfaComplianceTestLog (
      L"[%s] FFA001: %s\n",
      (Status == EFI_NOT_READY) ? L"INCONCLUSIVE" : L"FAILED",
      Message
      );
  }

  return Status;
}
