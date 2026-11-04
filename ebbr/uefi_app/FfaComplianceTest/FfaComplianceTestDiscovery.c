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

EFI_STATUS
FfaDiscover (
  OUT FFA_DISCOVERY_INFO  *Discovery,
  OUT FFA_RESULT_REASON   *Reason
  )
{
  EFI_STATUS  Status;

  Discovery->Presence = FfaPresenceUnknown;
  Discovery->Conduit  = FfaConduitNone;
  Discovery->Version  = 0;
  *Reason             = FfaImplementationNotConfirmed;

  Status = FfaGetConduit (&Discovery->Conduit, Reason);
  if (EFI_ERROR (Status)) {
    return EFI_NOT_READY;
  }

  FfaComplianceTestLog (
    L"  PSCI conduit: %s; querying FF-A instance with caller version 1.2.\n",
    (Discovery->Conduit == FfaConduitSmc) ? L"SMC" : L"HVC"
    );
  Status = FfaInvokeVersion (
             Discovery->Conduit,
             FFA_REQUIRED_CALLER_VERSION,
             &Discovery->Version
             );
  if (EFI_ERROR (Status)) {
    *Reason = (Status == EFI_NOT_READY) ? FfaExceptionLevelUnsuitable :
              FfaConduitUnavailable;
    return EFI_NOT_READY;
  }

  if (((Discovery->Version & BIT31) == 0) &&
      (ARM_FFA_MAJOR_VERSION_GET (Discovery->Version) != 0))
  {
    Discovery->Presence = FfaPresent;
  }

  // NOT_SUPPORTED is ambiguous. Neither PSCI availability nor the absence
  // of an FF-A DT node establishes FF-A presence or absence. This standalone
  // application has no independent authoritative presence/absence source
  // for the same caller and FF-A instance. FfaNotImplemented and confirmed
  // presence with NOT_SUPPORTED remain future extensions; do not synthesize
  // them from a PSCI method, a disabled DT node, or a native firmware driver.
  // Do not probe another ABI (which finalizes negotiation), or retry with
  // caller 1.0 when the inherited negotiation state cannot be established.
  return EFI_SUCCESS;
}
