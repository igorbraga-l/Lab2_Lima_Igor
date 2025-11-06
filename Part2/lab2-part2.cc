/*
 * Copyright (c) 2013 ResiliNets, ITTC, University of Kansas
 *
 * SPDX-License-Identifier: GPL-2.0-only
 *
 * Authors: Justin P. Rohrer, Truc Anh N. Nguyen <annguyen@ittc.ku.edu>, Siddharth Gangadhar
 * <siddharth@ittc.ku.edu>
 *
 * James P.G. Sterbenz <jpgs@ittc.ku.edu>, director
 * ResiliNets Research Group  https://resilinets.org/
 * Information and Telecommunication Technology Center (ITTC)
 * and Department of Electrical Engineering and Computer Science
 * The University of Kansas Lawrence, KS USA.
 *
 * Work supported in part by NSF FIND (Future Internet Design) Program
 * under grant CNS-0626918 (Postmodern Internet Architecture),
 * NSF grant CNS-1050226 (Multilayer Network Resilience Analysis and Experimentation on GENI),
 * US Department of Defense (DoD), and ITTC at The University of Kansas.
 *
 * "TCP Westwood(+) Protocol Implementation in ns-3"
 * Siddharth Gangadhar, Trúc Anh Ngọc Nguyễn , Greeshma Umapathi, and James P.G. Sterbenz,
 * ICST SIMUTools Workshop on ns-3 (WNS3), Cannes, France, March 2013
 */

 #include "ns3/applications-module.h"
 #include "ns3/core-module.h"
 #include "ns3/enum.h"
 #include "ns3/error-model.h"
 #include "ns3/event-id.h"
 #include "ns3/flow-monitor-helper.h"
 #include "ns3/internet-module.h"
 #include "ns3/ipv4-global-routing-helper.h"
 #include "ns3/network-module.h"
 #include "ns3/point-to-point-module.h"
 #include "ns3/tcp-header.h"
 #include "ns3/traffic-control-module.h"
 #include "ns3/udp-header.h"
 
 #include <fstream>
 #include <iostream>
 #include <string>
 
 using namespace ns3;
 
 NS_LOG_COMPONENT_DEFINE("lab2-part2");
 
 static std::map<uint32_t, bool> firstCwnd;                      //!< First congestion window.
 static std::map<uint32_t, bool> firstSshThr;                    //!< First SlowStart threshold.
 static std::map<uint32_t, bool> firstRtt;                       //!< First RTT.
 static std::map<uint32_t, bool> firstRto;                       //!< First RTO.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>> cWndStream; //!< Congstion window output stream.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>>
     ssThreshStream; //!< SlowStart threshold output stream.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>> rttStream;      //!< RTT output stream.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>> rtoStream;      //!< RTO output stream.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>> nextTxStream;   //!< Next TX output stream.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>> nextRxStream;   //!< Next RX output stream.
 static std::map<uint32_t, Ptr<OutputStreamWrapper>> inFlightStream; //!< In flight output stream.
 static std::map<uint32_t, uint32_t> cWndValue;                      //!< congestion window value.
 static std::map<uint32_t, uint32_t> ssThreshValue;                  //!< SlowStart threshold value.
 
 /**
  * Get the Node Id From Context.
  *
  * @param context The context.
  * @return the node ID.
  */
 static uint32_t
 GetNodeIdFromContext(std::string context)
 {
     const std::size_t n1 = context.find_first_of('/', 1);
     const std::size_t n2 = context.find_first_of('/', n1 + 1);
     return std::stoul(context.substr(n1 + 1, n2 - n1 - 1));
 }
 
 /**
  * Congestion window tracer.
  *
  * @param context The context.
  * @param oldval Old value.
  * @param newval New value.
  */
 static void
 CwndTracer(std::string context, uint32_t oldval, uint32_t newval)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     if (firstCwnd[nodeId])
     {
         *cWndStream[nodeId]->GetStream() << "0.0 " << oldval << std::endl;
         firstCwnd[nodeId] = false;
     }
     *cWndStream[nodeId]->GetStream() << Simulator::Now().GetSeconds() << " " << newval << std::endl;
     cWndValue[nodeId] = newval;
 
     if (!firstSshThr[nodeId])
     {
         *ssThreshStream[nodeId]->GetStream()
             << Simulator::Now().GetSeconds() << " " << ssThreshValue[nodeId] << std::endl;
     }
 }
 
 /**
  * Slow start threshold tracer.
  *
  * @param context The context.
  * @param oldval Old value.
  * @param newval New value.
  */
 static void
 SsThreshTracer(std::string context, uint32_t oldval, uint32_t newval)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     if (firstSshThr[nodeId])
     {
         *ssThreshStream[nodeId]->GetStream() << "0.0 " << oldval << std::endl;
         firstSshThr[nodeId] = false;
     }
     *ssThreshStream[nodeId]->GetStream()
         << Simulator::Now().GetSeconds() << " " << newval << std::endl;
     ssThreshValue[nodeId] = newval;
 
     if (!firstCwnd[nodeId])
     {
         *cWndStream[nodeId]->GetStream()
             << Simulator::Now().GetSeconds() << " " << cWndValue[nodeId] << std::endl;
     }
 }
 
 /**
  * RTT tracer.
  *
  * @param context The context.
  * @param oldval Old value.
  * @param newval New value.
  */
 static void
 RttTracer(std::string context, Time oldval, Time newval)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     if (firstRtt[nodeId])
     {
         *rttStream[nodeId]->GetStream() << "0.0 " << oldval.GetSeconds() << std::endl;
         firstRtt[nodeId] = false;
     }
     *rttStream[nodeId]->GetStream()
         << Simulator::Now().GetSeconds() << " " << newval.GetSeconds() << std::endl;
 }
 
 /**
  * RTO tracer.
  *
  * @param context The context.
  * @param oldval Old value.
  * @param newval New value.
  */
 static void
 RtoTracer(std::string context, Time oldval, Time newval)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     if (firstRto[nodeId])
     {
         *rtoStream[nodeId]->GetStream() << "0.0 " << oldval.GetSeconds() << std::endl;
         firstRto[nodeId] = false;
     }
     *rtoStream[nodeId]->GetStream()
         << Simulator::Now().GetSeconds() << " " << newval.GetSeconds() << std::endl;
 }
 
 /**
  * Next TX tracer.
  *
  * @param context The context.
  * @param old Old sequence number.
  * @param nextTx Next sequence number.
  */
 static void
 NextTxTracer(std::string context, SequenceNumber32 old [[maybe_unused]], SequenceNumber32 nextTx)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     *nextTxStream[nodeId]->GetStream()
         << Simulator::Now().GetSeconds() << " " << nextTx << std::endl;
 }
 
 /**
  * In-flight tracer.
  *
  * @param context The context.
  * @param old Old value.
  * @param inFlight In flight value.
  */
 static void
 InFlightTracer(std::string context, uint32_t old [[maybe_unused]], uint32_t inFlight)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     *inFlightStream[nodeId]->GetStream()
         << Simulator::Now().GetSeconds() << " " << inFlight << std::endl;
 }
 
 /**
  * Next RX tracer.
  *
  * @param context The context.
  * @param old Old sequence number.
  * @param nextRx Next sequence number.
  */
 static void
 NextRxTracer(std::string context, SequenceNumber32 old [[maybe_unused]], SequenceNumber32 nextRx)
 {
     uint32_t nodeId = GetNodeIdFromContext(context);
 
     *nextRxStream[nodeId]->GetStream()
         << Simulator::Now().GetSeconds() << " " << nextRx << std::endl;
 }
 
 /**
  * Congestion window trace connection.
  *
  * @param cwnd_tr_file_name Congestion window trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceCwnd(std::string cwnd_tr_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     cWndStream[nodeId] = ascii.CreateFileStream(cwnd_tr_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) +
                         "/$ns3::TcpL4Protocol/SocketList/0/CongestionWindow",
                     MakeCallback(&CwndTracer));
 }
 
 /**
  * Slow start threshold trace connection.
  *
  * @param ssthresh_tr_file_name Slow start threshold trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceSsThresh(std::string ssthresh_tr_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     ssThreshStream[nodeId] = ascii.CreateFileStream(ssthresh_tr_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) +
                         "/$ns3::TcpL4Protocol/SocketList/0/SlowStartThreshold",
                     MakeCallback(&SsThreshTracer));
 }
 
 /**
  * RTT trace connection.
  *
  * @param rtt_tr_file_name RTT trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceRtt(std::string rtt_tr_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     rttStream[nodeId] = ascii.CreateFileStream(rtt_tr_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) + "/$ns3::TcpL4Protocol/SocketList/0/RTT",
                     MakeCallback(&RttTracer));
 }
 
 /**
  * RTO trace connection.
  *
  * @param rto_tr_file_name RTO trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceRto(std::string rto_tr_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     rtoStream[nodeId] = ascii.CreateFileStream(rto_tr_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) + "/$ns3::TcpL4Protocol/SocketList/0/RTO",
                     MakeCallback(&RtoTracer));
 }
 
 /**
  * Next TX trace connection.
  *
  * @param next_tx_seq_file_name Next TX trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceNextTx(std::string& next_tx_seq_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     nextTxStream[nodeId] = ascii.CreateFileStream(next_tx_seq_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) +
                         "/$ns3::TcpL4Protocol/SocketList/0/NextTxSequence",
                     MakeCallback(&NextTxTracer));
 }
 
 /**
  * In flight trace connection.
  *
  * @param in_flight_file_name In flight trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceInFlight(std::string& in_flight_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     inFlightStream[nodeId] = ascii.CreateFileStream(in_flight_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) +
                         "/$ns3::TcpL4Protocol/SocketList/0/BytesInFlight",
                     MakeCallback(&InFlightTracer));
 }
 
 /**
  * Next RX trace connection.
  *
  * @param next_rx_seq_file_name Next RX trace file name.
  * @param nodeId Node ID.
  */
 static void
 TraceNextRx(std::string& next_rx_seq_file_name, uint32_t nodeId)
 {
     AsciiTraceHelper ascii;
     nextRxStream[nodeId] = ascii.CreateFileStream(next_rx_seq_file_name);
     Config::Connect("/NodeList/" + std::to_string(nodeId) +
                         "/$ns3::TcpL4Protocol/SocketList/0/RxBuffer/NextRxSequence", 
                     MakeCallback(&NextRxTracer));
 }
 
 int
 main(int argc, char* argv[])
 {
     std::string transport_prot = "TcpWestwoodPlus";
     double errorRate = 0.00001;
     std::string dataRate = "1Mbps";
     std::string delay = "20ms";
     std::string access_bandwidth = "10Mbps";
     std::string access_delay = "45ms";
     bool tracing = true;
     std::string prefix_file_name = "scratch/results/Congestion_Control";
     uint64_t data_mbytes = 0;
     uint32_t mtu_bytes = 400;
     uint16_t nFlows = 1;
     double duration = 20.0;
     uint32_t run = 0;
     bool flow_monitor = true;
     bool pcap = false;
     bool sack = true;
     std::string queue_disc_type = "ns3::PfifoFastQueueDisc";
     std::string recovery = "ns3::TcpClassicRecovery";
 
     CommandLine cmd(__FILE__);
     cmd.AddValue("transport_prot",
                  "Transport protocol to use: TcpNewReno, TcpLinuxReno, "
                  "TcpHybla, TcpHighSpeed, TcpHtcp, TcpVegas, TcpScalable, TcpVeno, "
                  "TcpBic, TcpYeah, TcpIllinois, TcpWestwoodPlus, TcpLedbat, "
                  "TcpLp, TcpDctcp, TcpCubic, TcpBbr",
                  transport_prot);
     cmd.AddValue("errorRate", "Packet error rate", errorRate);
     cmd.AddValue("dataRate", "Bottleneck dataRate", dataRate);
     cmd.AddValue("delay", "Bottleneck delay", delay);
     cmd.AddValue("nFlows", "Number of flows", nFlows);
     cmd.AddValue("tracing", "tracing or not",tracing);
     cmd.AddValue("prefix_file_name", "Prefix for trace file names", prefix_file_name);
     cmd.AddValue("run", "Run number for RNG seed", run);
     cmd.Parse(argc, argv);
 
     transport_prot = std::string("ns3::") + transport_prot;
 
     SeedManager::SetSeed(1);
     SeedManager::SetRun(run);
 
     // User may find it convenient to enable logging
     // LogComponentEnable("TcpVariantsComparison", LOG_LEVEL_ALL);
     // LogComponentEnable("BulkSendApplication", LOG_LEVEL_INFO);
     // LogComponentEnable("PfifoFastQueueDisc", LOG_LEVEL_ALL);
 
     // Calculate the ADU size
     Header* temp_header = new Ipv4Header();
     uint32_t ip_header = temp_header->GetSerializedSize();
     NS_LOG_LOGIC("IP Header size is: " << ip_header);
     delete temp_header;
     temp_header = new TcpHeader();
     uint32_t tcp_header = temp_header->GetSerializedSize();
     NS_LOG_LOGIC("TCP Header size is: " << tcp_header);
     delete temp_header;
     uint32_t tcp_adu_size = mtu_bytes - 20 - (ip_header + tcp_header);
     NS_LOG_LOGIC("TCP ADU size is: " << tcp_adu_size);
 
     // Set the simulation start and stop time
     double start_time = 1.0;
     double stop_time = duration;
 
 
     
     // Select TCP variant
     TypeId tcpTid;
     NS_ABORT_MSG_UNLESS(TypeId::LookupByNameFailSafe(transport_prot, &tcpTid),
                         "TypeId " << transport_prot << " not found");
     Config::SetDefault("ns3::TcpL4Protocol::SocketType",
                        TypeIdValue(TypeId::LookupByName(transport_prot)));
 
     // Create gateways, sources, and sinks
 
     NodeContainer nodes;
     nodes.Create(5); 
     NodeContainer n0n1 = NodeContainer(nodes.Get(0), nodes.Get(1));
     NodeContainer n1n2 = NodeContainer(nodes.Get(1), nodes.Get(2));
     NodeContainer n2n3 = NodeContainer(nodes.Get(2), nodes.Get(3)); 
     NodeContainer n2n4 = NodeContainer(nodes.Get(2), nodes.Get(4));
 
     InternetStackHelper stack;
     stack.Install(nodes);
 
     PointToPointHelper p2pAccess;
     p2pAccess.SetDeviceAttribute("DataRate", StringValue("100Mbps"));
     p2pAccess.SetChannelAttribute("Delay", StringValue("0.01ms"));
     NetDeviceContainer d0d1 = p2pAccess.Install(n0n1);
 
     PointToPointHelper p2pBottleneck;
     p2pBottleneck.SetDeviceAttribute("DataRate", StringValue(dataRate));
     p2pBottleneck.SetChannelAttribute("Delay", StringValue(delay));
     Ptr<RateErrorModel> em = CreateObject<RateErrorModel>();
     em->SetAttribute("ErrorRate", DoubleValue(errorRate));
     p2pBottleneck.SetDeviceAttribute("ReceiveErrorModel", PointerValue(em));
     NetDeviceContainer d1d2 = p2pBottleneck.Install(n1n2);
 
     PointToPointHelper p2pDest1;
     p2pDest1.SetDeviceAttribute("DataRate", StringValue("100Mbps"));
     p2pDest1.SetChannelAttribute("Delay", StringValue("0.01ms"));
     NetDeviceContainer d2d3 = p2pDest1.Install(n2n3);
 
     PointToPointHelper p2pDest2;
     p2pDest2.SetDeviceAttribute("DataRate", StringValue("100Mbps"));
     p2pDest2.SetChannelAttribute("Delay", StringValue("50ms"));
     NetDeviceContainer d2d4 = p2pDest2.Install(n2n4);
 
 
     NS_LOG_INFO("Assign IP Addresses.");
     Ipv4AddressHelper address;
     address.SetBase("10.1.1.0", "255.255.255.0");
     Ipv4InterfaceContainer i0i1 = address.Assign(d0d1);
 
     address.SetBase("10.1.2.0", "255.255.255.0");
     Ipv4InterfaceContainer i1i2 = address.Assign(d1d2);
 
     address.SetBase("10.1.3.0", "255.255.255.0");
     Ipv4InterfaceContainer i2i3 = address.Assign(d2d3);
 
     address.SetBase("10.1.4.0", "255.255.255.0");
     Ipv4InterfaceContainer i2i4 = address.Assign(d2d4);
 
     Ipv4InterfaceContainer sinkInterfaces1 = i2i3; 
     Ipv4InterfaceContainer sinkInterfaces2 = i2i4; 
 
     NS_LOG_INFO("Initialize Global Routing.");
     Ipv4GlobalRoutingHelper::PopulateRoutingTables();
 
     uint16_t port = 50000;
     uint32_t halfFlows = nFlows / 2;
 
     for (uint32_t i = 0; i < halfFlows; i++)
     {
         Address sinkLocalAddress(InetSocketAddress(Ipv4Address::GetAny(), port));
         PacketSinkHelper sinkHelper("ns3::TcpSocketFactory", sinkLocalAddress);
         ApplicationContainer sinkApp = sinkHelper.Install(nodes.Get(3)); 
         sinkApp.Start(Seconds(0.0));
         sinkApp.Stop(Seconds(stop_time));
         port++;
     }
 
     for (uint32_t i = 0; i < halfFlows; i++)
     {
         Address sinkLocalAddress(InetSocketAddress(Ipv4Address::GetAny(), port));
         PacketSinkHelper sinkHelper("ns3::TcpSocketFactory", sinkLocalAddress);
         ApplicationContainer sinkApp = sinkHelper.Install(nodes.Get(4)); 
         sinkApp.Start(Seconds(0.0));
         sinkApp.Stop(Seconds(stop_time));
         port++;
     }
 
     port = 50000;
 
     for (uint32_t i = 0; i < halfFlows; i++)
     {
         AddressValue remoteAddress(
             InetSocketAddress(sinkInterfaces1.GetAddress(1, 0), port));
         
         Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(tcp_adu_size));
         BulkSendHelper ftp("ns3::TcpSocketFactory", Address()); 
         ftp.SetAttribute("Remote", remoteAddress);
         ftp.SetAttribute("SendSize", UintegerValue(tcp_adu_size));
         ftp.SetAttribute("MaxBytes", UintegerValue(data_mbytes * 1000000)); 
         ApplicationContainer sourceApp = ftp.Install(nodes.Get(0)); 
         sourceApp.Start(Seconds(start_time)); 
         sourceApp.Stop(Seconds(stop_time - 3)); 
         port++;
     }
 
 
     for (uint32_t i = 0; i < halfFlows; i++)
     {
         AddressValue remoteAddress(
             InetSocketAddress(sinkInterfaces2.GetAddress(1, 0), port));
         
         Config::SetDefault("ns3::TcpSocket::SegmentSize", UintegerValue(tcp_adu_size));
         BulkSendHelper ftp("ns3::TcpSocketFactory", Address()); 
         ftp.SetAttribute("Remote", remoteAddress);
         ftp.SetAttribute("SendSize", UintegerValue(tcp_adu_size));
         ftp.SetAttribute("MaxBytes", UintegerValue(data_mbytes * 1000000)); 
         ApplicationContainer sourceApp = ftp.Install(nodes.Get(0)); 
         sourceApp.Start(Seconds(start_time)); 
         sourceApp.Stop(Seconds(stop_time - 3)); 
         port++;
     }
 
     if (tracing)
     {
         std::ofstream ascii;
         Ptr<OutputStreamWrapper> ascii_wrap;
         ascii.open(prefix_file_name + "-ascii");
         ascii_wrap = new OutputStreamWrapper(prefix_file_name + "-ascii", std::ios::out);
         stack.EnableAsciiIpv4All(ascii_wrap);
 
         if (nFlows > 0) 
         {
             uint16_t index = 0; 
             std::string flowString = "-flow0"; 
 
             uint32_t sourceNodeId = 0; 
 
             uint32_t sinkNodeId = 3; 
     
             firstCwnd[sourceNodeId] = true;
             firstSshThr[sourceNodeId] = true;
             firstRtt[sourceNodeId] = true;
             firstRto[sourceNodeId] = true;
     
 
             firstCwnd[sinkNodeId] = true;
             firstSshThr[sinkNodeId] = true;
             firstRtt[sinkNodeId] = true;
             firstRto[sinkNodeId] = true;
     
             Simulator::Schedule(Seconds(start_time + 0.00001),
                                 &TraceCwnd,
                                 prefix_file_name + flowString + "-cwnd.data",
                                 sourceNodeId);
             Simulator::Schedule(Seconds(start_time + 0.00001),
                                 &TraceSsThresh,
                                 prefix_file_name + flowString + "-ssth.data",
                                 sourceNodeId);
             Simulator::Schedule(Seconds(start_time + 0.00001),
                                 &TraceRtt,
                                 prefix_file_name + flowString + "-rtt.data",
                                 sourceNodeId);
             Simulator::Schedule(Seconds(start_time + 0.00001),
                                 &TraceRto,
                                 prefix_file_name + flowString + "-rto.data",
                                 sourceNodeId);
             Simulator::Schedule(Seconds(start_time + 0.00001),
                                 &TraceNextTx,
                                 prefix_file_name + flowString + "-next-tx.data",
                                 sourceNodeId);
             Simulator::Schedule(Seconds(start_time + 0.00001),
                                 &TraceInFlight,             
                                 prefix_file_name + flowString + "-inflight.data",
                                 sourceNodeId);
     
             
             Simulator::Schedule(Seconds(start_time + 0.1),
                                 &TraceNextRx,
                                 prefix_file_name + flowString + "-next-rx.data",
                                 sinkNodeId); 
         }
     }
 
     if (pcap)
     {
         p2pAccess.EnablePcapAll(prefix_file_name, true);
         p2pBottleneck.EnablePcapAll(prefix_file_name, true);
     }
     // Flow monitor
     FlowMonitorHelper flowHelper;
     if (flow_monitor)
     {
         flowHelper.InstallAll();
     }
 
     Simulator::Stop(Seconds(stop_time));
     Simulator::Run();
 
     double flowDuration = duration - start_time; 
     uint64_t totalRxBytesDest1 = 0;
     uint64_t totalRxBytesDest2 = 0;
   
     for (uint32_t i = 0; i < halfFlows; ++i)
     {
         Ptr<Application> app = nodes.Get(3)->GetApplication(i);
         Ptr<PacketSink> sink = DynamicCast<PacketSink>(app);
         if (sink)
         {
             totalRxBytesDest1 += sink->GetTotalRx();
         }
         else
         {
             std::cerr << "Erro: Sink não encontrado no Nó 3, app " << i << std::endl;
         }
     }
 
   
     for (uint32_t i = 0; i < halfFlows; ++i)
     {
         Ptr<Application> app = nodes.Get(4)->GetApplication(i);
         Ptr<PacketSink> sink = DynamicCast<PacketSink>(app);
         if (sink)
         {
             totalRxBytesDest2 += sink->GetTotalRx();
         }
         else
         {
             std::cerr << "Erro: Sink não encontrado no Nó 4, app " << i << std::endl;
         }
     }
 
 
     double avgGoodputDest1 = 0;
     double avgGoodputDest2 = 0;
 
     if (halfFlows > 0) 
     {
         avgGoodputDest1 = (totalRxBytesDest1 * 8.0) / (flowDuration * halfFlows);
         avgGoodputDest2 = (totalRxBytesDest2 * 8.0) / (flowDuration * halfFlows);
     }
 
     std::cout << "AvgGoodput_Dest1: " << avgGoodputDest1 << " bps" << std::endl;
     std::cout << "AvgGoodput_Dest2: " << avgGoodputDest2 << " bps" << std::endl;
 
     if (flow_monitor)
     {
         flowHelper.SerializeToXmlFile(prefix_file_name + ".flowmonitor", true, true);
     }   
 
     Simulator::Destroy();
     return 0;
 }
 