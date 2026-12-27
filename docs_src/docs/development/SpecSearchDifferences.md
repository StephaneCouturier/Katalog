---
id: SpecSearchDifferences
title: Search Differences
description: Requirements for the Differences option of the Search
version: "3.1"
---

# SEARCH DIFFERENCES

![Status](https://img.shields.io/badge/Status-Draft-orange) ![Version](https://img.shields.io/badge/Version-3.1-blue) ![Implementation](https://img.shields.io/badge/Implementation-backlog-lightgrey)

## Context

The Search *Differences* option compares the files of two devices, chosen in
*Between* and *And*.

## Functional requirements — *what the system does*

| ID | Requirement | Status |
|----|-------------|--------|
| SDF-F1 | Differences lists the files of the two chosen devices that have no match in the other on all the fields ticked in *On*. With *Checksum ≠*, it lists the files that match on the other ticked fields but have different checksums. It does not depend on *File attributes* being ticked. | [Backlog] |
