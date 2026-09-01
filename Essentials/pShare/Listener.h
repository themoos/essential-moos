/*
 * MulticastListener.h
 *
 *  Created on: Aug 27, 2012
 *      Author: pnewman
 */

#ifndef MULTICASTLISTENER_H_
#define MULTICASTLISTENER_H_

/*
 *
 */
#include "MOOS/libMOOS/Utils/SafeList.h"
#include "MOOS/libMOOS/Utils/MOOSThread.h"
#include "MOOS/libMOOS/Comms/MOOSMsg.h"
#include "MOOS/libMOOS/Utils/IPV4Address.h"

#include <set>
#include <string>

namespace MOOS {

class Listener {
public:

	Listener(SafeList<CMOOSMsg> & queue, const MOOS::IPV4Address & address,bool multicast);
	virtual ~Listener();
	bool Run();

	/** Restrict this route to datagrams from these source addresses.  An
	 * empty set (the default) accepts from anywhere, which is what pShare
	 * has always done. */
	void SetAllowedSources(const std::set<std::string> & allowed);
	std::string host(){return address_.host();};
	unsigned int port(){return address_.port();};
	bool multicast(){return multicast_;};
protected:
	bool ListenLoop();
	CMOOSThread thread_;
	SafeList<CMOOSMsg > & queue_;

	IPV4Address address_;

	bool multicast_;

	/** source addresses this route will accept, empty means anywhere */
	std::set<std::string> allowed_sources_;

public:
	static bool dispatch(void * pParam)
	{
		Listener* pMe = (Listener*)pParam;
		return pMe->ListenLoop();
	}


};

}

#endif /* MULTICASTLISTENER_H_ */
