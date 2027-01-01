#include "revolution/fa_system.h"

void FaRequestCall(FaRequest* request) {
    switch (request->command) {
    case FA_COMMAND_CREATE:
        request->result = (s32)pf2_create(request->data, request->param);
        break;
    case FA_COMMAND_OPEN:
        request->result = (s32)pf2_fopen(request->data, request->data2);
        break;
    case FA_COMMAND_CLOSE:
        request->result = (s32)pf2_fclose(request->data);
        break;
    case FA_COMMAND_READ:
        request->result = (s32)pf2_fread(request->data, request->param, request->param2, request->data2);
        break;
    case FA_COMMAND_WRITE:
        request->result = (s32)pf2_fwrite(request->data, request->param, request->param2, request->data2);
        break;
    case FA_COMMAND_SEEK:
        request->result = (s32)pf2_fseek(request->data, request->param, request->param2);
        break;
    case FA_COMMAND_REMOVE:
        request->result = (s32)pf2_remove(request->data);
        break;
    case FA_COMMAND_RENAME:
        request->result = (s32)pf2_rename(request->data, request->data2);
        break;
    case FA_COMMAND_MOVE:
        request->result = (s32)pf2_move(request->data, request->data2);
        break;
    case FA_COMMAND_MKDIR:
        request->result = (s32)pf2_mkdir(request->data);
        break;
    case FA_COMMAND_CREATEDIR:
        request->result = (s32)pf2_createdir(request->data, request->param, request->data2);
        break;
    case FA_COMMAND_RMDIR:
        request->result = (s32)pf2_rmdir(request->data);
        break;
    case FA_COMMAND_CHDIR:
        request->result = (s32)pf2_chdir(request->data);
        break;
    case FA_COMMAND_STAT:
        request->result = (s32)pf2_fstat(request->data, request->data2);
        break;
    case FA_COMMAND_CHMOD:
        request->result = (s32)pf2_chmod(request->data, request->param);
        break;
    case FA_COMMAND_MOUNT:
        request->result = (s32)pf2_mount(request->drive);
        break;
    case FA_COMMAND_UNMOUNT:
        request->result = (s32)pf2_unmount(request->drive, request->param);
        break;
    case FA_COMMAND_FORMAT:
        request->result = (s32)pf2_format(request->drive, request->data);
        break;
    case FA_COMMAND_BUFFERING:
        request->result = (s32)pf2_buffering(request->drive, request->param);
        break;
    case FA_COMMAND_FERROR:
        request->result = (s32)pf2_ferror(request->data);
        break;
    case FA_COMMAND_FEOF:
        request->result = (s32)pf2_feof(request->data);
        break;
    case FA_COMMAND_ERRNUM:
        request->result = (s32)pf2_errnum();
        break;
    case FA_COMMAND_GETDEV:
        request->result = (s32)pf2_devinf(request->drive, request->data);
        break;
    case FA_COMMAND_SETVOL:
        request->result = (s32)pf2_setvol(request->drive, request->data);
        break;
    case FA_COMMAND_GETVOL:
        request->result = (s32)pf2_getvol(request->drive, request->data);
        break;
    case FA_COMMAND_RMVVOL:
        request->result = (s32)pf2_rmvvol(request->drive);
        break;
    case FA_COMMAND_CHDMOD:
        request->result = (s32)pf2_chdmod(request->data, request->param);
        break;
    case FA_COMMAND_CONCAT:
        request->result = (s32)pf2_fconcat(request->data, request->data2);
        break;
    case FA_COMMAND_ATTACH:
        request->result = (s32)pf2_attach(request->data, request->data2);
        break;
    case FA_COMMAND_DETACH:
        request->result = (s32)pf2_detach(request->drive);
        break;
    case FA_COMMAND_FSFIRST:
        request->result = (s32)pf2_fsfirst(request->data, request->param, request->data2);
        break;
    case FA_COMMAND_FSNEXT:
        request->result = (s32)pf2_fsnext(request->data);
        break;
    case FA_COMMAND_FSEXEC:
        request->result = (s32)pf2_fsexec(request->data, request->param, request->drive);
        break;
    case FA_COMMAND_SETUPFSI:
        request->result = (s32)pf2_setupfsi(request->drive, (s16)request->param);
        break;
    case FA_COMMAND_SETCLSTLINK:
        request->result = (s32)pf2_setclstlink(request->drive, request->param, request->data);
        break;
    case FA_COMMAND_FSETCLSTLINK:
        request->result = (s32)pf2_fsetclstlink(request->data, request->param, request->data2);
        break;
    case FA_COMMAND_SYNC:
        request->result = (s32)pf2_sync(request->drive, request->param);
        break;
    case FA_COMMAND_FSYNC:
        request->result = (s32)pf2_fsync(request->data);
        break;
    case FA_COMMAND_APPEND:
        request->result = (s32)pf2_fappend(request->data, request->param);
        break;
    case FA_COMMAND_ADJUST:
        request->result = (s32)pf2_fadjust(request->data);
        break;
    case FA_COMMAND_INFO:
        request->result = (s32)pf2_finfo(request->data, request->data2);
        break;
    case FA_COMMAND_SETTAILBUF:
        request->result = (s32)pf2_settailbuf(request->drive, request->param, request->data);
        break;
    case FA_COMMAND_DERRNUM:
        request->result = (s32)pf2_derrnum(request->drive);
        break;
    case FA_COMMAND_COMBINE:
        request->result = (s32)pf2_combine(request->data, request->data2);
        break;
    case FA_COMMAND_DIVIDE:
        request->result = (s32)pf2_divide(request->data, request->data2, request->param);
        break;
    case FA_COMMAND_XDIVIDE:
        request->result = (s32)pf2_xdivide(request->data, request->data2, request->param);
        break;
    case FA_COMMAND_CINSERT:
        request->result = (s32)pf2_cinsert(request->data, request->param, request->param2);
        break;
    case FA_COMMAND_INSERT:
        request->result = (s32)pf2_insert(request->data, request->param);
        break;
    case FA_COMMAND_CDELETE:
        request->result = (s32)pf2_cdelete(request->data, request->param, request->param2);
        break;
    case FA_COMMAND_CUT:
        request->result = (s32)pf2_cut(request->data, request->param);
        break;
    case FA_COMMAND_SETVOLCFG:
        request->result = (s32)pf2_setvolcfg(request->drive, request->data);
        break;
    case FA_COMMAND_GETVOLCFG:
        request->result = (s32)pf2_getvolcfg(request->drive, request->data);
        break;
    case FA_COMMAND_SETCODE:
        request->result = (s32)pf2_setcode(request->data);
        break;
    case FA_COMMAND_OPENDIR:
        request->result = (s32)pf2_opendir(request->data);
        break;
    case FA_COMMAND_CLOSEDIR:
        request->result = (s32)pf2_closedir(request->data);
        break;
    case FA_COMMAND_READDIR:
        request->result = (s32)pf2_readdir(request->data, request->data2);
        break;
    case FA_COMMAND_TELLDIR:
        request->result = (s32)pf2_telldir(request->data, request->data2);
        break;
    case FA_COMMAND_SEEKDIR:
        request->result = (s32)pf2_seekdir(request->data, request->param);
        break;
    case FA_COMMAND_REWINDDIR:
        request->result = (s32)pf2_rewinddir(request->data);
        break;
    case FA_COMMAND_FCHDIR:
        request->result = (s32)pf2_fchdir(request->data);
        break;
    case FA_COMMAND_REGCTX:
        request->result = (s32)pf2_regctx();
        break;
    case FA_COMMAND_UNREGCTX:
        request->result = (s32)pf2_unregctx();
        break;
    case FA_COMMAND_LOCK:
        request->result = (s32)pf2_flock(request->data, request->param);
        break;
    case FA_COMMAND_SETENCODE:
        request->result = (s32)pf2_setencode(request->param);
        break;
    case FA_COMMAND_ISWRITEPROTECTED:
        request->result = (s32)pf2_iswriteprotected(request->drive);
        break;
    case FA_COMMAND_NONE:
        break;
    default:
        request->result = -1;
        break;
    }
}
