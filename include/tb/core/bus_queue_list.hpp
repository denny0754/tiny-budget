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
static constexpr auto kSysRestart = "sys.restart";
static constexpr auto kSysRestartModule = "sys.module.restart";

static constexpr auto kSecUserSignIn = "sec.user.sign_in";
static constexpr auto kSecUserSignUp = "sec.user.sign_up";

static constexpr auto kDbIdnRead = "db.idn.read";
static constexpr auto kDbIdnWrite = "db.idn.write";
static constexpr auto kDbIdnQuery = "db.idn.query";
static constexpr auto kDbIdnInsert = "db.idn.insert";
static constexpr auto kDbIdnDelete = "db.idn.delete";

//NOTE: Count and Data could be actually grouped under a single
//		command `db.idn.result`. This though would require the
//		addition of metadata in the JSON message (e.g.: `resultType` or something)
//		as well as having the requestor make checks on whether the result is a count or data.
static constexpr auto kDbIdnResultData = "db.idn.result.data";
static constexpr auto kDbIdnResultCount = "db.idn.result.count";

}

#endif