/* AbiCollab - Code to enable the modification of remote documents.
 * Copyright (C) 2007 by Marc Maurer <uwog@uwog.net>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */

#ifndef __TCPCOCOAACCOUNTHANDLER__
#define __TCPCOCOAACCOUNTHANDLER__

#include <backends/tcp/xp/TCPAccountHandler.h>

class TCPCocoaAccountHandler : public TCPAccountHandler
{
public:
	TCPCocoaAccountHandler();
	static AccountHandler * static_constructor();

	virtual void embedDialogWidgets(void * pEmbeddingParent) override;
	virtual void removeDialogWidgets(void * pEmbeddingParent) override;
	virtual void loadProperties() override;
	virtual void storeProperties() override;

	void eventGroupChanged();

private:
	void * m_box;
	void * m_server;
	void * m_client;
	void * m_address;
	void * m_port;
	void * m_allow;
	void * m_listen;
	void * m_startup;
};

#endif
