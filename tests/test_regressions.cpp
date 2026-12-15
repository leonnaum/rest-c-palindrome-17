#include "../src/database.hpp"
#include "../src/json.hpp"
#include <iostream>

int main() {
    int total=0, failed=0;
    auto check=[&](const std::string& name,bool ok) {
        ++total; if (!ok) ++failed;
        std::cout<<(ok ? "PASS " : "FAIL ")<<total<<" "<<name<<'\n';
    };
    const std::string invalid[]={
        "{}tail", "{", "[]", "null", "{\"a\":1}", "{\"a\":null}",
        "{\"a\":\"x\",\"a\":\"y\"}", "{\"a\":\"x\",}",
        "{\"a\":\"\\uD800\"}", "{\"a\":\"\\q\"}"
    };
    for (std::size_t i=0;i<sizeof(invalid)/sizeof(invalid[0]);++i) {
        bool rejected=false;
        try { JsonInput::JsonReader(invalid[i]).object(); }
        catch (const std::exception&) { rejected=true; }
        check("strict JSON rejects malformed case "+std::to_string(i+1),rejected);
    }
    std::string controls;
    for (int c=0;c<32;++c) controls+=static_cast<char>(c);
    std::string body="{\"value\":\""+jesc(controls)+"\"}";
    check("JSON roundtrip all 32 control characters",
          JsonInput::JsonReader(body).object().at("value")==controls);
    body="{\"value\":\""+jesc("Ёж \\\"")+"\"}";
    check("JSON roundtrip Unicode quotes and slash",
          JsonInput::JsonReader(body).object().at("value")=="Ёж \\\"");
    if (!load_sqlite_dll() || sqlite3_open(":memory:",&db)!=0) return 2;
    for (auto sql : {
        "CREATE TABLE users(id INTEGER PRIMARY KEY,username TEXT UNIQUE,password TEXT);",
        "CREATE TABLE sessions(token TEXT,user_id INTEGER);",
        "CREATE TABLE works(id INTEGER PRIMARY KEY,user_id INTEGER);",
        "CREATE TABLE logs(datetime TEXT,status TEXT,message TEXT);",
        "INSERT INTO users VALUES (1,'alice','before');",
        "INSERT INTO sessions VALUES ('one',1),('two',1);",
        "INSERT INTO works VALUES (1,1);"
    }) if (!db_run(sql)) return 2;
    check("missing password target is not success",
          db_change_password("missing","after")==DbResult::not_found);
    db_run("CREATE TRIGGER fail_session_delete BEFORE DELETE ON sessions BEGIN SELECT RAISE(FAIL,'test'); END;");
    check("password transaction reports failed revocation",
          db_change_password("alice","after")==DbResult::error);
    check("failed revocation rolls password back",
          db_row("SELECT password FROM users WHERE id=1;")[0]=="before");
    check("failed revocation keeps both sessions",db_all("SELECT * FROM sessions;").size()==2);
    db_run("DROP TRIGGER fail_session_delete;");
    check("password and revocation commit together",
          db_change_password("alice","after")==DbResult::ok);
    check("new password value saved",db_row("SELECT password FROM users WHERE id=1;")[0]=="after");
    check("all old sessions removed",db_all("SELECT * FROM sessions;").empty());
    db_run("INSERT INTO sessions VALUES ('three',1);");
    db_run("CREATE TRIGGER fail_user_delete BEFORE DELETE ON users BEGIN SELECT RAISE(FAIL,'test'); END;");
    check("deletion failure is reported",db_delete_user("alice")==DbResult::error);
    check("failed deletion restores user",!db_row("SELECT id FROM users WHERE id=1;").empty());
    check("failed deletion restores works",db_all("SELECT * FROM works;").size()==1);
    check("failed deletion restores sessions",db_all("SELECT * FROM sessions;").size()==1);
    db_run("DROP TRIGGER fail_user_delete;");
    check("related deletion commits",db_delete_user("alice")==DbResult::ok);
    check("deleted user has no works or sessions",db_all("SELECT * FROM works;").empty() &&
          db_all("SELECT * FROM sessions;").empty() && db_all("SELECT * FROM users;").empty());
    check("missing delete target is reported",db_delete_user("alice")==DbResult::not_found);
    write_log("TEST","timestamp regression");
    auto stamp=db_row("SELECT datetime FROM logs;");
    check("new logs have timestamp",!stamp.empty() && stamp[0].size()==19);
    check("database integrity",db_row("PRAGMA integrity_check;")[0]=="ok");
    sqlite3_close(db);db=nullptr;
    std::cout<<total-failed<<"/"<<total<<" passed\n";
    return failed ? 1 : 0;
}
