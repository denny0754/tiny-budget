#ifndef TB_CORE_DB_REPO_PARTNER_REPOSITORY_HPP
#define TB_CORE_DB_REPO_PARTNER_REPOSITORY_HPP

#include "core/db/repo/Repository.hpp"
#include "core/models/dto/Partner.hpp"

#include <string>

namespace tb::db
{

class PartnerRepository : public tb::db::Repository
{
public:
	explicit PartnerRepository(const std::shared_ptr<Wt::Dbo::Session>& session);

	tb::dto::DataResult<tb::dto::Partner> Create(const tb::dto::CreatePartnerCommand& data);

	tb::dto::DataResult<tb::dto::Partner> Update(const tb::dto::UpdatePartnerCommand& data);

	tb::dto::EmptyDataResult Delete(const std::string& guid);

	tb::dto::DataResult<tb::dto::Partner> GetOne(const std::string& guid) const;

	tb::dto::SlicedDataResult<tb::dto::Partner> GetMany(const tb::dto::QueryPartnerCommand& query = {}) const;

	tb::dto::DataCountResult Count(const tb::dto::QueryPartnerCommand& query = {}) const;
}; // cl PartnerRepository

} // ns tb::db

#endif