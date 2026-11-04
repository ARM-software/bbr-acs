/** @file

  Copyright (c) 2026, Arm Ltd. All rights reserved.<BR>

  This program and the accompanying materials are licensed and made available
  under the terms and conditions of the BSD License which accompanies this
  distribution.  The full text of the license may be found at
  http://opensource.org/licenses/bsd-license.php

  THE PROGRAM IS DISTRIBUTED UNDER THE BSD LICENSE ON AN "AS IS" BASIS,
  WITHOUT WARRANTIES OR REPRESENTATIONS OF ANY KIND, EITHER EXPRESS OR IMPLIED.

**/
/*++

Module Name:
  FfaComplianceTestMain.c

Abstract:
  Invokes the FF-A compliance checks and reports their combined result.

--*/

#include <Uefi.h>

#include <Library/PrintLib.h>
#include <Library/UefiApplicationEntryPoint.h>
#include <Library/UefiLib.h>

#include "FfaComplianceTest.h"

/**
  Writes a formatted message to the UEFI console.

  @param[in] Format  The Unicode format string.
  @param[in] ...     The format arguments.
**/
VOID
FfaComplianceTestLog (
  IN CONST CHAR16  *Format,
  ...
  )
{
  VA_LIST  Marker;
  CHAR16   Buffer[1024];

  VA_START (Marker, Format);
  UnicodeVSPrint (Buffer, sizeof (Buffer), Format, Marker);
  VA_END (Marker);
  Print (L"%s", Buffer);
}

/** Stable reason names for ACS log collection. **/
STATIC
CONST CHAR16 *
FfaResultReasonString (
  IN FFA_RESULT_REASON  Reason
  )
{
  switch (Reason) {
    case FfaVersionCompatible:
      return L"COMPATIBLE_VERSION";
    case FfaIncompatibleMajorVersion:
      return L"INCOMPATIBLE_MAJOR_VERSION";
    case FfaIncompatibleMinorVersion:
      return L"INCOMPATIBLE_MINOR_VERSION";
    case FfaVersionNotSupported:
      return L"VERSION_NOT_SUPPORTED";
    case FfaImplementationNotConfirmed:
      return L"IMPLEMENTATION_NOT_CONFIRMED";
    case FfaImplementationAbsent:
      return L"IMPLEMENTATION_ABSENT";
    case FfaAccessDenied:
      return L"ACCESS_DENIED";
    case FfaInvalidResponse:
      return L"INVALID_RESPONSE";
    case FfaFdtNotAvailable:
      return L"FDT_NOT_AVAILABLE";
    case FfaConduitUnavailable:
      return L"CONDUIT_UNAVAILABLE";
    case FfaExceptionLevelUnsuitable:
      return L"EXCEPTION_LEVEL_UNSUITABLE";
    default:
      return L"UNKNOWN_REASON";
  }
}

typedef
EFI_STATUS
(EFIAPI *FFA_COMPLIANCE_CHECK)(
  OUT FFA_RESULT_REASON  *Reason
  );

STATIC CONST FFA_COMPLIANCE_CHECK  mComplianceChecks[] = {
  FfaComplianceTestVersionCheck
};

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
  )
{
  EFI_STATUS         Status;
  EFI_STATUS         CheckStatus;
  UINTN              Index;
  UINTN              Passed;
  UINTN              Failed;
  UINTN              Inconclusive;
  CONST CHAR16       *Result;
  FFA_RESULT_REASON  Reason;

  (VOID)ImageHandle;
  (VOID)SystemTable;

  Status       = EFI_SUCCESS;
  Passed       = 0;
  Failed       = 0;
  Inconclusive = 0;

  FfaComplianceTestLog (L"Running EBBR FF-A Version Compatibility Test\n\n");
  for (Index = 0; Index < ARRAY_SIZE (mComplianceChecks); Index++) {
    Reason      = FfaImplementationNotConfirmed;
    CheckStatus = mComplianceChecks[Index] (&Reason);
    FfaComplianceTestLog (L"FFA_REASON: %s\n", FfaResultReasonString (Reason));
    if (CheckStatus == EFI_SUCCESS) {
      Passed++;
    } else if (CheckStatus == EFI_NOT_READY) {
      Inconclusive++;

      if (Reason == FfaImplementationNotConfirmed) {
        FfaComplianceTestLog (
          L"Skipping further FF-A compliance tests.\n"
          );
        break;
      }
    } else if (EFI_ERROR (CheckStatus)) {
      Failed++;
      if (!EFI_ERROR (Status)) {
        Status = CheckStatus;
      }
    } else {
      Inconclusive++;
      FfaComplianceTestLog (
        L"[INCONCLUSIVE] Check %u returned an unexpected warning: %r\n",
        Index + 1,
        CheckStatus
        );
    }
  }

  if (Failed != 0) {
    Result = L"FAILED";
  } else if ((Inconclusive != 0) || (Passed == 0)) {
    Result = L"INCONCLUSIVE";
    Status = EFI_NOT_READY;
  } else {
    Result = L"PASSED";
    Status = EFI_SUCCESS;
  }

  FfaComplianceTestLog (
    L"\nTests passed: %u; failed: %u; inconclusive: %u\n",
    Passed,
    Failed,
    Inconclusive
    );
  FfaComplianceTestLog (L"FFA_RESULT: %s\n", Result);
  return Status;
}
