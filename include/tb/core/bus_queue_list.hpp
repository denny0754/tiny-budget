#ifndef TB_CORE_BUS_QUEUE_LIST_HPP
#define TB_CORE_BUS_QUEUE_LIST_HPP

#include <string>

namespace tb::core::qmcs
{

/*
	Queue Module Commands

	Format:
		|> <MODULE ACRONYM>.<?SUB MODULE ACRONYM>.[<?COMMAND CATEGORIES>].<ACTION>
		Legend:
			<> Mandatory
			<?> Optional
			[] List

	Modules/Sub Modules Acronym:
		- System			- sys
		- Database			- db
		- Security			- sec
		- User Interface	- ui
		- Identity			- idn # Sub module of Database
		- Transaction		- trx # Sub module of Database
		- Transaction Item	- txi # Sub module of Database
		- Account			- acc # Sub module of Database
		- Partner			- par # Sub module of Database
		- List				- lst # Sub module of Database
		- Book				- bok # Sub module of Database
		- Product			- pdt # Sub module of Database
*/

static constexpr auto kSysStop = "sys.stop";

static constexpr auto kTbmSecUserSignIn = "sec.user.sign_in";
static constexpr auto kTbmSecUserSignUp = "sec.user.sign_up";

static constexpr auto kDbIdnRead = "db.idn.read";
static constexpr auto kDbIdnWrite = "db.idn.write";
static constexpr auto kDbIdnQuery = "db.idn.query";

}

#endif