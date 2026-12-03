#pragma once

#include <string>
#include <vector>

struct LexDetectStrings
{
    std::string              lang;
    std::string              firstLine;
    std::vector<std::string> extensions;
};

inline const std::vector<LexDetectStrings> defaultLexDetectStrings = {
    // a '+' in front of the lexer name means the string can appear anywhere in the
    // first line of the document.
    // a '-' in front of the lexer name means the string must appear
    // at the beginning of the first line of the document
    {"+C/C++", "*- C++ -*"},
    {"-Xml", "<?xml"},
    {"-Bash", "<?php"},
    {"-Bash", "#!/bin/sh"},
    {"-Bash", "#!/bin/bash"},
    {"-Bash", "#! /bin/bash"},
    {"-Html", "<html>"},
    {"-Html", "<!DOCTYPE html>"},
    {"-Java", "#!groovy"},
    {"-Java", "#!/usr/bin/env groovy"},
    {"-JavaScript", "#!/usr/bin/env zx"}};
