// This file can be included several times.

#ifndef SET_CONFIG_DOMAIN
#error "SET_CONFIG_DOMAIN macro not defined"
#define SET_CONFIG_DOMAIN(CONFIGDOMAIN) ;
#endif

// ExClient v3：全部变量（DDNet 官方 + TClient + ExClient）合并进单一 EXCLIENT 域，
// 统一保存到 exclient/settings.cfg。
SET_CONFIG_DOMAIN(ConfigDomain::EXCLIENT)
#include "config_variables.h"

SET_CONFIG_DOMAIN(ConfigDomain::EXCLIENT)
#include "config_variables_tclient.h"

SET_CONFIG_DOMAIN(ConfigDomain::EXCLIENT)
#include "config_variables_exclient.h"
