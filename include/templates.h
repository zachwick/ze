/**
 * @file templates.h
 * @brief Template registry loaded from Scheme plugins.
 * @defgroup templates Templates
 * @ingroup core
 * @{
 */
#pragma once

#include <libguile.h>

/** Register or replace a template from a Scheme alist. */
SCM scmRegisterTemplate(SCM spec);

/** @} */
