
#ifndef _included_computergenerator_h
#define _included_computergenerator_h


class Computer;
class LogBank;
class BankAccount;
class Person;
class Agent;
class Gateway;


// Every computer is made by two functions: one for the computer with its records
// and systems, one for its screens. The screens are not saved, LoadScreens makes
// them again.

Gateway *generateLocalMachine ();
void generateUplinkInternalServicesSystem ();
void generateUplinkTestMachine ();
void generateUplinkCreditsMachine ();
void generateReconnectedCreditsMachine ();
void generateSourceReactor ();
void generateGlobalCriminalDatabase ();
void generateGlobalIntelligenceAgency ();
void generateInternationalSocialSecurityDatabase ();
void generateInternationalAcademicDatabase ();
void generateInterNIC ();
void generatePhoneDatabase ();
void generateProtoVision ();
void generateOCP ();
void generateSJGames ();
void generateIntroversion ();
Computer *generatePublicAccessServer ( char const *companyname );
Computer *generatePublicSalesServer ( char const *companyname );
Computer *generatePublicNetworkAccessServer ( char const *companyname );
Computer *generateInternalServicesMachine ( char const *companyname );
Computer *generateCentralMainframe ( char const *companyname );
Computer *generatePublicBankServer ( char const *companyname );
Computer *generateEmptyFileServer ( char const *companyname );
Computer *generateProjectServer ( char const *companyname );
Computer *generateGateway ( char const *companyname );
Computer *generateEbsServer ( char const *companyname );
Computer *generateLiftingServer ( char const *companyname );
Computer *generateACLServer ( char const *companyname );
Computer *generateLAN ( char const *companyname );
Computer *generateNameServer ( char const *companyname );
Computer *generateVoicePhoneSystem ( char const *companyname );
Gateway *generateAuxiliaryGateway ( int TYPE, Agent *agent );
Computer *generatePersonalComputer ( Person *person );
Computer *generateComputer ( char const *companyname, int TYPE );
Computer *generateAccessTerminal ( char const *companyname );
void generateRandomData ( Computer *comp );
void generateStockMarket ();
void generateUplinkPublicAccessServer ();
void generateRandomBankLogs ( Computer *comp, BankAccount *account );

void generateLocalMachineScreens ( Computer *comp );
void generateUplinkInternalServicesSystemScreens ( Computer *comp );
void generateUplinkTestMachineScreens ( Computer *comp );
void generateUplinkCreditsMachineScreens ( Computer *comp );
void generateReconnectedCreditsMachineScreens ( Computer *comp );
void generateSourceReactorScreens ( Computer *comp );
void generateGlobalCriminalDatabaseScreens ( Computer *comp );
void generateInternationalSocialSecurityDatabaseScreens ( Computer *comp );
void generateInternationalAcademicDatabaseScreens ( Computer *comp );
void generateInterNICScreens ( Computer *comp );
void generatePhoneDatabaseScreens ( Computer *comp );
void generateProtoVisionScreens ( Computer *comp );
void generateOCPScreens ( Computer *comp );
void generateSJGamesScreens ( Computer *comp );
void generateIntroversionScreens ( Computer *comp );
void generateAccessTerminalScreens ( Computer *comp );
void generatePublicAccessServerScreens ( Computer *comp );
void generatePublicSalesServerScreens ( Computer *comp );
void generatePublicNetworkAccessServerScreens ( Computer *comp );
void generateInternalServicesMachineScreens ( Computer *comp );
void generateCentralMainframeScreens ( Computer *comp );
void generatePublicBankServerScreens ( Computer *comp );
void generateEmptyFileServerScreens ( Computer *comp );
void generateProjectServerScreens ( Computer *comp );
void generateGatewayScreens ( Computer *comp );
void generateEbsServerScreens ( Computer *comp );
void generateLiftingServerScreens ( Computer *comp );
void generateACLServerScreens ( Computer *comp );
void generateNameServerScreens ( Computer *comp );
void generatePersonalComputerScreens ( Computer *comp );
void generateVoicePhoneSystemScreens ( Computer *comp );
void generateAuxiliaryGatewayScreens ( Gateway *gateway );
void generateStockMarketScreens ( Computer *comp );
void generateUplinkPublicAccessServerScreens ( Computer *comp );


void LoadScreens ( Computer *comp );			// Rebuilds the screens of a loaded computer


#endif

