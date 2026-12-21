/* AbiWord
 * Copyright (C) 2026
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#pragma once

#include <string>

class XAP_Frame;

/* Chemin de sauvegarde plus récent que le document, ou chaîne vide. */
std::string AP_findNewerRecoveryPath(const std::string & originalPath);

/* Base UntitledN dans le répertoire privé, pour un document sans nom. */
std::string AP_recoveryUntitledBase(int untitledNumber);

/* Propose la restauration d'une sauvegarde plus récente. */
void AP_offerRecovery(XAP_Frame * frame);
