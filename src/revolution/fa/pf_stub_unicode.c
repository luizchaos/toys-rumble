#include "revolution/fa_system.h"

void FaRequestCallWide(FaRequest* request) {
    switch (request->command) {
    case FA_COMMAND_WIDE_CREATE:
        request->result = (s32)pf2_w_create(request->data, request->param);
        break;
    case FA_COMMAND_WIDE_OPEN:
        request->result = (s32)pf2_w_fopen(request->data, request->data2);
        break;
    case FA_COMMAND_WIDE_REMOVE:
        request->result = (s32)pf2_w_remove(request->data);
        break;
    case FA_COMMAND_WIDE_RENAME:
        request->result = (s32)pf2_w_rename(request->data, request->data2);
        break;
    case FA_COMMAND_WIDE_MOVE:
        request->result = (s32)pf2_w_move(request->data, request->data2);
        break;
    case FA_COMMAND_WIDE_MKDIR:
        request->result = (s32)pf2_w_mkdir(request->data);
        break;
    case FA_COMMAND_WIDE_CREATEDIR:
        request->result = (s32)pf2_w_createdir(request->data, request->param, request->data2);
        break;
    case FA_COMMAND_WIDE_RMDIR:
        request->result = (s32)pf2_w_rmdir(request->data);
        break;
    case FA_COMMAND_WIDE_CHDIR:
        request->result = (s32)pf2_w_chdir(request->data);
        break;
    case FA_COMMAND_WIDE_STAT:
        request->result = (s32)pf2_w_fstat(request->data, request->data2);
        break;
    case FA_COMMAND_WIDE_CHMOD:
        request->result = (s32)pf2_w_chmod(request->data, request->param);
        break;
    case FA_COMMAND_WIDE_CHDMOD:
        request->result = (s32)pf2_w_chdmod(request->data, request->param);
        break;
    case FA_COMMAND_WIDE_CONCAT:
        request->result = (s32)pf2_w_fconcat(request->data, request->data2);
        break;
    case FA_COMMAND_WIDE_FSFIRST:
        request->result = (s32)pf2_w_fsfirst(request->data, request->param, request->data2);
        break;
    case FA_COMMAND_WIDE_FSNEXT:
        request->result = (s32)pf2_w_fsnext(request->data);
        break;
    case FA_COMMAND_WIDE_FSEXEC:
        request->result = (s32)pf2_w_fsexec(request->data, request->param, request->drive);
        break;
    case FA_COMMAND_WIDE_COMBINE:
        request->result = (s32)pf2_w_combine(request->data, request->data2);
        break;
    case FA_COMMAND_WIDE_DIVIDE:
        request->result = (s32)pf2_w_divide(request->data, request->data2, request->param);
        break;
    case FA_COMMAND_WIDE_XDIVIDE:
        request->result = (s32)pf2_w_xdivide(request->data, request->data2, request->param);
        break;
    case FA_COMMAND_WIDE_CINSERT:
        request->result = (s32)pf2_w_cinsert(request->data, request->param, request->param2);
        break;
    case FA_COMMAND_WIDE_INSERT:
        request->result = (s32)pf2_w_insert(request->data, request->param);
        break;
    case FA_COMMAND_WIDE_CDELETE:
        request->result = (s32)pf2_w_cdelete(request->data, request->param, request->param2);
        break;
    case FA_COMMAND_WIDE_CUT:
        request->result = (s32)pf2_w_cut(request->data, request->param);
        break;
    case FA_COMMAND_WIDE_OPENDIR:
        request->result = (s32)pf2_w_opendir(request->data);
        break;
    default:
        request->result = -1;
        break;
    }
}
