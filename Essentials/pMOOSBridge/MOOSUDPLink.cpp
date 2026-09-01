/*
 *  MOOSUDPLink.cpp
 *  MOOS
 *
 *  Created by pnewman on 16/05/2009.
 *  Copyright 2009 Oxford University. All rights reserved.
 *
 */

#include "MOOSUDPLink.h"
#include "MOOS/libMOOS/Comms/XPCUdpSocket.h"
#include "MOOS/libMOOS/Utils/MOOSException.h"
#include <cstring>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>


#define MAX_UDP_PKT_SIZE 65536


bool _ListenCB(void * pParam)
{
    CMOOSUDPLink* pMe = (CMOOSUDPLink* )pParam;
    return pMe->ListenLoop();
    
}


CMOOSUDPLink::CMOOSUDPLink()
{
    m_pUDPSocket = NULL;
    m_nLocalPort = -1;
}

bool CMOOSUDPLink::Run(int nLocalPort)
{
    
    m_nLocalPort = nLocalPort;
    
    //input socket
    m_pUDPSocket = new XPCUdpSocket(m_nLocalPort);
    
    //its likely we want tp broadcast
    
    m_pUDPSocket->vSetBroadcast(true);
    
    if(nLocalPort!=-1)
    {
    
        try
        {
            m_pUDPSocket->vBindSocket();
        }
        catch (XPCException e)
        {
            MOOSTrace(e.sGetException());
            return false;
        }
        
        m_ListenThread.Initialise(_ListenCB,this);
        m_ListenThread.Start();
    }

    return true;

}

bool CMOOSUDPLink::Post(CMOOSMsg & M,const std::string & sHost, long int nPort)
{
    
    if(m_pUDPSocket==NULL)
        return MOOSFail("CMOOSUDPLink::Post No functioning UDP socket - has run been called\n");
    
    
    MOOSMSG_LIST OutBox;
    OutBox.push_back(M);

    CMOOSCommPkt P;
    
    P.Serialize(OutBox, true, false);
    
    try
    {
        if(P.GetStreamLength()>MAX_UDP_PKT_SIZE)
        {
            //too big
            throw XPCException("serialised packet is too big to send ....ask for an upgrade");    
        }
        
        int nSent = m_pUDPSocket->iSendMessageTo(P.Stream(),P.GetStreamLength(),nPort,sHost);
        
        
        if(nSent!=P.GetStreamLength())
        {
            //something abd happened..
            throw XPCException("failed to send mailbox as datagram");
        }
        else
        {
            //MOOSTrace("sent %d bytes\n", nSent);
        }
    }
    catch(XPCException e)
    {
        MOOSTrace("CMOOSUdpLink::PostLoop Exception caught %s\n",e.sGetException());
    }
    
    
    return true;
    
}

bool CMOOSUDPLink::Fetch(MOOSMSG_LIST & M)
{
    m_InLock.Lock();
    	M.splice(M.begin(),m_InBox);
    m_InLock.UnLock();
    return true;
}




void CMOOSUDPLink::SetAllowedSources(const std::set<std::string> & Allowed)
{
    m_AllowedSources = Allowed;
}

bool CMOOSUDPLink::ListenLoop()
{
    //MOOSTrace("listening for incoming data packets on port %d\n",m_nLocalPort);
    unsigned char Buff[MAX_UDP_PKT_SIZE];
    
    while(!m_ListenThread.IsQuitRequested())
    {
        //read with the sender's address in hand.  Whatever arrives here is
        //injected into the local community with the provenance it claims, so
        //a bridge which knows its peers should be able to say so.
        struct sockaddr_in From;
        socklen_t FromLen = sizeof(From);
        memset(&From,0,sizeof(From));

        int nRead = recvfrom(m_pUDPSocket->iGetSocketFd(),
                             (char*)Buff,
                             sizeof(Buff),
                             0,
                             (struct sockaddr*)&From,
                             &FromLen);

        if(nRead<=0)
        {
            //nothing usable: do not spin, and do not abandon the link either
            MOOSPause(10);
            continue;
        }

        if(!m_AllowedSources.empty())
        {
            std::string sFrom(inet_ntoa(From.sin_addr));
            if(m_AllowedSources.find(sFrom)==m_AllowedSources.end())
            {
                //not one of the peers this bridge was configured for
                continue;
            }
        }

        CMOOSCommPkt P;
        
        try
        {
			ReadPktFromArray(Buff, nRead, P);

            m_InLock.Lock();
            {
            	if(P.Serialize(m_InBox,false))
                {
                	MOOSTrace("%d MOOSMsg's held\n",m_InBox.size());
                }
                else
                {
                    MOOSTrace("failed to serialise CommPacket to Mailbox");
                }
                
            }
            m_InLock.UnLock();
            
        }
        catch (CMOOSException e)
        {
            MOOSTrace("failed to serialise udp datagram to a CommPacket");
        }
            
        
    	
    }
    
	return true;
}



bool CMOOSUDPLink::ReadPktFromArray(unsigned char *pBuffer,int nBytes, CMOOSCommPkt& PktRx)
{
    
    int nRqd=0;
    int q = 0;
    while((nRqd=PktRx.GetBytesRequired())!=0)
    {
        if(q+nRqd<=nBytes)
        {
            memcpy(PktRx.NextWrite(),pBuffer+q,nRqd);
            PktRx.OnBytesWritten(PktRx.NextWrite(),nRqd);
            //PktRx.Fill(pBuffer+q,nRqd);
            q+=nRqd;
        }
        else
        {
            throw CMOOSException("UDP Packet was too small! Gross Error");            
        }
    }
    
    return true;
}


