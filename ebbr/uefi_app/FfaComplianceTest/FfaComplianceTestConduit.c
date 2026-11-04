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

#include <Guid/Fdt.h>
#include <Library/ArmHvcLib.h>
#include <Library/ArmLib.h>
#include <Library/ArmSmcLib.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/FdtLib.h>
#include <Library/UefiLib.h>

/** Compares an FDT property with a single, terminated string within its length. **/
STATIC
BOOLEAN
FfaPropertyEquals (
  IN CONST CHAR8  *Property,
  IN INT32        Length,
  IN CONST CHAR8  *Value
  )
{
  return (BOOLEAN)((Property != NULL) &&
                   (Length == (INT32)(AsciiStrLen (Value) + 1)) &&
                   (CompareMem (Property, Value, (UINTN)Length) == 0));
}

/** Checks status on the node and its ancestors without trusting string lengths. **/
STATIC
BOOLEAN
FfaNodeIsEnabled (
  IN CONST VOID  *Fdt,
  IN INT32       Node
  )
{
  CONST CHAR8  *Property;
  INT32        Length;

  while (Node >= 0) {
    Property = FdtGetProp (Fdt, Node, "status", &Length);
    if (Property == NULL) {
      if (Length != -FDT_ERR_NOTFOUND) {
        return FALSE;
      }
    } else if (!FfaPropertyEquals (Property, Length, "okay") &&
               !FfaPropertyEquals (Property, Length, "ok"))
    {
      return FALSE;
    }

    if (Node == 0) {
      return TRUE;
    }

    Node = FdtParentOffset (Fdt, Node);
  }

  return FALSE;
}

/**
  Checks the exception level allowed for the selected instruction.

  This does not verify the FF-A instance or inherited negotiation state.
**/
STATIC
BOOLEAN
FfaExceptionLevelSupportsConduit (
  IN FFA_CONDUIT  Conduit
  )
{
  UINTN  CurrentEl;

  CurrentEl = ArmReadCurrentEL ();
  return (BOOLEAN)(((Conduit == FfaConduitSmc) &&
                    ((CurrentEl == AARCH64_EL1) || (CurrentEl == AARCH64_EL2))) ||
                   ((Conduit == FfaConduitHvc) && (CurrentEl == AARCH64_EL1)));
}

EFI_STATUS
FfaGetConduit (
  OUT FFA_CONDUIT        *Conduit,
  OUT FFA_RESULT_REASON  *Reason
  )
{
  STATIC CONST CHAR8  *CONST PsciCompatible[] = {
    "arm,psci-1.0", "arm,psci-0.2", "arm,psci"
  };
  EFI_STATUS   Status;
  VOID         *Fdt;
  INT32        Node;
  INT32        SelectedNode;
  INT32        Length;
  UINTN        Index;
  CONST CHAR8  *Method;
  FFA_CONDUIT  SelectedConduit;

  *Conduit = FfaConduitNone;
  *Reason  = FfaConduitUnavailable;
  Status   = EfiGetSystemConfigurationTable (&gFdtTableGuid, &Fdt);
  if (EFI_ERROR (Status) || (Fdt == NULL)) {
    *Reason = FfaFdtNotAvailable;
    return EFI_NOT_READY;
  }

  if (FdtCheckHeader (Fdt) != 0) {
    return EFI_NOT_READY;
  }

  SelectedNode    = -1;
  SelectedConduit = FfaConduitNone;
  for (Index = 0; Index < ARRAY_SIZE (PsciCompatible); Index++) {
    Node = -1;
    while (TRUE) {
      Node = FdtNodeOffsetByCompatible (Fdt, Node, PsciCompatible[Index]);
      if (Node == -FDT_ERR_NOTFOUND) {
        break;
      }

      if (Node < 0) {
        return EFI_NOT_READY;
      }

      if (!FfaNodeIsEnabled (Fdt, Node)) {
        continue;
      }

      // A node may list several PSCI versions. Count that node only once.
      if (Node == SelectedNode) {
        continue;
      }

      // Multiple enabled PSCI nodes do not identify an unambiguous conduit.
      if (SelectedNode >= 0) {
        return EFI_NOT_READY;
      }

      Method = FdtGetProp (Fdt, Node, "method", &Length);
      if (FfaPropertyEquals (Method, Length, "smc")) {
        SelectedConduit = FfaConduitSmc;
      } else if (FfaPropertyEquals (Method, Length, "hvc")) {
        SelectedConduit = FfaConduitHvc;
      } else {
        return EFI_NOT_READY;
      }

      SelectedNode = Node;
    }
  }

  if (SelectedConduit == FfaConduitNone) {
    return EFI_NOT_READY;
  }

  if (!FfaExceptionLevelSupportsConduit (SelectedConduit)) {
    *Reason = FfaExceptionLevelUnsuitable;
    return EFI_NOT_READY;
  }

  // PSCI supplies a conduit hint, not proof of an FF-A instance.
  *Conduit = SelectedConduit;
  return EFI_SUCCESS;
}

EFI_STATUS
FfaInvokeVersion (
  IN  FFA_CONDUIT  Conduit,
  IN  UINT32       CallerVersion,
  OUT UINT32       *Version
  )
{
  ARM_SMC_ARGS  SmcArgs;
  ARM_HVC_ARGS  HvcArgs;

  if (Version == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  *Version = 0;
  if ((Conduit != FfaConduitSmc) && (Conduit != FfaConduitHvc)) {
    return EFI_UNSUPPORTED;
  }

  if (!FfaExceptionLevelSupportsConduit (Conduit)) {
    return EFI_NOT_READY;
  }

  // FFA_VERSION uses the SMC32/HVC32 convention: w0-w7.
  if (Conduit == FfaConduitSmc) {
    ZeroMem (&SmcArgs, sizeof (SmcArgs));
    SmcArgs.Arg0 = ARM_FID_FFA_VERSION;
    SmcArgs.Arg1 = CallerVersion;
    ArmCallSmc (&SmcArgs);
    *Version = (UINT32)SmcArgs.Arg0;
  } else {
    ZeroMem (&HvcArgs, sizeof (HvcArgs));
    HvcArgs.Arg0 = ARM_FID_FFA_VERSION;
    HvcArgs.Arg1 = CallerVersion;
    ArmCallHvc (&HvcArgs);
    *Version = (UINT32)HvcArgs.Arg0;
  }

  return EFI_SUCCESS;
}
