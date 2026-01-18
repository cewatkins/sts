// UI validation logic: portable C versions of session/record checks
#include "include/sts.h"
#include <stdlib.h> // getenv

static int _allow_all(void)
{
    static int inited = 0;
    static int flag = 0;
    if (!inited)
    {
        const char *e = getenv("STS_ALLOW_ALL");
        flag = (e && (e[0] == '1' || e[0] == 'y' || e[0] == 'Y' || e[0] == 't' || e[0] == 'T')) ? 1 : 0;
        inited = 1;
    }
    return flag;
}

int ui_is_action_allowed_for_record(const ChatRecord *rec, int count, int code)
{
    if (!rec)
        return 0;
    if (_allow_all())
        return 1;
    // Check LPSTR at +0xF8 for a decimal token equal to `code`
    int hit = lpstr_contains_decimal_equal_to(rec->lpstr_f8, (unsigned)code);
    int allow = 0;
    if (!hit)
    {
        // Enforce numeric limits with a 99 cap
        if (count < rec->limit32 && count < 99)
        {
            allow = 0;
        }
        else
        {
            allow = 1;
        }
        // Special-case override: if overrideCode >= 0 and equals `code`, force allow
        if (rec->overrideCode >= 0 && code == rec->overrideCode)
        {
            allow = 1;
        }
    }
    else
    {
        allow = 1;
    }
    return allow;
}

int ui_is_action_allowed_for_session(const Session *sess, unsigned code)
{
    if (!sess)
        return 0;
    if (_allow_all())
        return 1;
    // Try the three LPSTR tables
    if (lpstr_contains_decimal_equal_to(sess->table1, code))
        return 1;
    if (lpstr_contains_decimal_equal_to(sess->table2, code))
        return 1;
    if (lpstr_contains_decimal_equal_to(sess->table3, code))
        return 1;

    // Attempt to copy an alternate buffer (models copy-to-stack behavior). If present, allow.
    uint8_t tmp[256];
    if (lpstr_copy_to_stackbuf_ff(sess->altBuf, tmp, sizeof(tmp)))
    {
        return 1;
    }

    // Fallback numeric constraints analogous to the decompiled logic:
    // If (param4 < param6 && param4 < 99) OR (param3 < limitByte) then disallow; else allow.
    if (((sess->param4 < sess->param6) && (sess->param4 < 99)) || (sess->param3 < (unsigned)sess->limitByte))
    {
        return 0;
    }
    return 1;
}
