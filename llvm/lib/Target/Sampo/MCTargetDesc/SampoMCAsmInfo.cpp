//===-- SampoMCAsmInfo.cpp - Sampo Asm Properties -------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// This file contains the declarations of the SampoMCAsmInfo properties.
//
//===----------------------------------------------------------------------===//

#include "SampoMCAsmInfo.h"
#include "llvm/TargetParser/Triple.h"

using namespace llvm;

SampoMCAsmInfo::SampoMCAsmInfo(const Triple &TT) {
  // Sampo is always little-endian
  IsLittleEndian = true;

  // Code and data pointers are 16 bits
  CodePointerSize = 2;
  CalleeSaveStackSlotSize = 2;

  // Assembly syntax
  CommentString = ";";
  LabelSuffix = ":";

  // Data directives
  Data8bitsDirective = "\t.byte\t";
  Data16bitsDirective = "\t.word\t";
  Data32bitsDirective = "\t.long\t";

  // Symbol attributes
  PrivateGlobalPrefix = ".L";
  PrivateLabelPrefix = ".L";

  // Alignment
  AlignmentIsInBytes = true;
  MinInstAlignment = 2;

  // We support debugging information
  SupportsDebugInformation = true;

  // We don't use CF1 directives
  UsesCFIWithoutEH = true;
}
