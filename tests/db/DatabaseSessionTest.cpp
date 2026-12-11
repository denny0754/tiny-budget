#include <gtest/gtest.h>

#include "core/db/GenericSession.hpp"
#include "core/db/repo/AuthRepository.hpp"
#include "core/db/repo/BookRepository.hpp"

#include "core/db/SecuritySession.hpp"
#include "core/db/UserSession.hpp"

#include "core/models/dbo/Security.hpp"
#include "core/models/dbo/User.hpp"

#include <Wt/Dbo/Transaction.h>

#include <memory>

TEST(database, security_session_init)
{
    auto session = std::make_unique<tb::db::SecuritySession>();
    session->Open(":memory:");
    EXPECT_NE(session->Session(), nullptr);
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Identity>(), "identity");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::PasswordCredential>(), "password_credential");
}

TEST(database, user_session_init)
{
    auto session = std::make_unique<tb::db::UserSession>();
    session->Open(":memory:");
    EXPECT_NE(session->Session(), nullptr);
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Book>(), "book");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Account>(), "account");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Partner>(), "partner");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Transaction>(), "transaction");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::TransactionItem>(), "transaction_item");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Product>(), "product");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::BookStatus>(), "book_status");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::BookStatusText>(), "book_status_text");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Currency>(), "currency");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::CurrencyText>(), "currency_text");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::AccountType>(), "account_type");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::AccountTypeText>(), "account_type_text");
    EXPECT_EQ(session->Session()->tableName<tb::dbo::Language>(), "language");
}

TEST(database, schema_indexes_are_created)
{
    auto securitySession = std::make_unique<tb::db::SecuritySession>();
    securitySession->Open(":memory:");
    EXPECT_EQ(
        securitySession->Session()->query<int>(
            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' AND name = 'idx_identity_email'")
            .resultValue(),
        1);

    auto userSession = std::make_unique<tb::db::UserSession>();
    userSession->Open(":memory:");
    EXPECT_EQ(
        userSession->Session()->query<int>(
            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' AND name = 'idx_book_created_on_guid'")
            .resultValue(),
        1);
    EXPECT_EQ(
        userSession->Session()->query<int>(
            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' AND name = 'idx_book_name_nocase'")
            .resultValue(),
        1);
    EXPECT_EQ(
        userSession->Session()->query<int>(
            "SELECT COUNT(*) FROM sqlite_master WHERE type = 'index' AND name = 'idx_transaction_item_book_id'")
            .resultValue(),
        1);
}

TEST(database, sign_in_fails_when_identity_has_no_credential)
{
    auto securitySession = std::make_unique<tb::db::SecuritySession>();
    securitySession->Open(":memory:");
    {
        Wt::Dbo::Transaction transaction(*securitySession->Session());
        auto identity = std::make_unique<tb::dbo::Identity>();
        identity->SetEmail("missing-credential@example.test");
        identity->SetFirstName("Test");
        identity->SetLastName("User");
        securitySession->Session()->add(std::move(identity));
        transaction.commit();
    }

    tb::db::AuthRepository repository(securitySession->Session());
    const auto result = repository.SignIn({ "missing-credential@example.test", "password" });
    EXPECT_TRUE(result.error);
    EXPECT_FALSE(result.error_message.empty());
}

TEST(database, book_keyset_pagination_returns_each_book_once)
{
    auto userSession = std::make_unique<tb::db::UserSession>();
    userSession->Open(":memory:");
    tb::db::BookRepository repository(userSession->Session());

    for (const auto* name : { "First book", "Second book", "Third book" })
    {
        const auto created = repository.Create({ name, "Description" });
        ASSERT_FALSE(created.error) << created.error_message;
    }

    tb::dto::QueryBookCommand firstQuery{};
    firstQuery.limit = 2;
    const auto firstPage = repository.GetMany(firstQuery);
    ASSERT_FALSE(firstPage.error) << firstPage.error_message;
    ASSERT_EQ(firstPage.data.size(), 2);
    ASSERT_TRUE(firstPage.next_cursor.has_value());

    tb::dto::QueryBookCommand secondQuery{};
    secondQuery.limit = 2;
    secondQuery.cursor = firstPage.next_cursor;
    const auto secondPage = repository.GetMany(secondQuery);
    ASSERT_FALSE(secondPage.error) << secondPage.error_message;
    ASSERT_EQ(secondPage.data.size(), 1);
    EXPECT_FALSE(secondPage.next_cursor.has_value());

    EXPECT_NE(firstPage.data[0].guid, firstPage.data[1].guid);
    EXPECT_NE(firstPage.data[0].guid, secondPage.data[0].guid);
    EXPECT_NE(firstPage.data[1].guid, secondPage.data[0].guid);
}

TEST(database, book_search_matches_prefix_not_arbitrary_substring)
{
    auto userSession = std::make_unique<tb::db::UserSession>();
    userSession->Open(":memory:");
    tb::db::BookRepository repository(userSession->Session());

    ASSERT_FALSE(repository.Create({ "Budget Planner", "Monthly records" }).error);
    ASSERT_FALSE(repository.Create({ "Personal Notes", "About budgeting" }).error);

    tb::dto::QueryBookCommand query{};
    query.search_term = "Bud";
    const auto result = repository.GetMany(query);
    ASSERT_FALSE(result.error) << result.error_message;
    ASSERT_EQ(result.data.size(), 1);
    EXPECT_EQ(result.data.front().name, "Budget Planner");
}
