/* GDExtension C ABI. A static method avoids sharing native object lifetimes across the game boundary. */
#include "gdextension_interface.h"
#include "battle.h"
#include <stdio.h>

static GDExtensionClassLibraryPtr library;
static GDExtensionInterfaceClassdbRegisterExtensionClass6 register_class;
static GDExtensionInterfaceClassdbRegisterExtensionClassMethod register_method;
static GDExtensionInterfaceClassdbUnregisterExtensionClass unregister_class;
static GDExtensionInterfaceStringNameNewWithLatin1Chars new_name;
static GDExtensionInterfaceStringNewWithUtf8Chars new_string;
static GDExtensionInterfaceVariantGetType type_of;
static GDExtensionTypeFromVariantConstructorFunc to_int;
static GDExtensionVariantFromTypeConstructorFunc from_string;
static GDExtensionPtrDestructor drop_string,drop_name;
static void *class_name;

static void ptr_call(void *ctx,void *obj,GDExtensionConstTypePtr const *p,void *out) {
    int args[5];
    for (int i=0;i<5;i++) args[i]=(int)*(int64_t const *)p[i];
    new_string(out,bw_snapshot(args));
}
static void call(void *ctx,void *obj,GDExtensionConstVariantPtr const *p,
                 GDExtensionInt count,void *out,GDExtensionCallError *err) {
    if (count!=5) {
        err->error=count<5 ? GDEXTENSION_CALL_ERROR_TOO_FEW_ARGUMENTS : GDEXTENSION_CALL_ERROR_TOO_MANY_ARGUMENTS;
        err->expected=5;
        return;
    }
    int args[5];
    for (int i=0;i<5;i++) {
        if (type_of(p[i])!=GDEXTENSION_VARIANT_TYPE_INT) {
            err->error=GDEXTENSION_CALL_ERROR_INVALID_ARGUMENT;
            err->argument=i;
            err->expected=GDEXTENSION_VARIANT_TYPE_INT;
            return;
        }
        int64_t value;
        to_int(&value,(void *)p[i]);
        args[i]=(int)value;
    }
    void *s;
    new_string(&s,bw_snapshot(args));
    from_string(out,&s);
    drop_string(&s);
    err->error=GDEXTENSION_CALL_OK;
}

static void start(void *ctx,GDExtensionInitializationLevel level) {
    if (level!=GDEXTENSION_INITIALIZATION_SCENE) return;
    void *parent,*method,*empty,*str,*arg_names[5];
    char const *labels[]={"operation","selection","target","x","z"};
    new_name(&class_name,"BreakwaterSim",0);
    new_name(&parent,"Object",0);
    new_name(&method,"dispatch",0);
    new_name(&empty,"",0);
    new_string(&str,"");
    GDExtensionClassCreationInfo6 info={.is_exposed=1,.is_abstract=1};
    register_class(library,&class_name,&parent,&info);
    GDExtensionPropertyInfo ret={.type=GDEXTENSION_VARIANT_TYPE_STRING,.name=&empty,
                                 .class_name=&empty,.hint_string=&str,.usage=6};
    GDExtensionPropertyInfo args[5];
    GDExtensionClassMethodArgumentMetadata meta[5]={0};
    for (int i=0;i<5;i++) {
        new_name(arg_names+i,labels[i],0);
        args[i]=ret;
        args[i].type=GDEXTENSION_VARIANT_TYPE_INT;
        args[i].name=arg_names+i;
    }
    GDExtensionClassMethodInfo api={
        .name=&method,.call_func=call,.ptrcall_func=ptr_call,
        .method_flags=GDEXTENSION_METHOD_FLAG_NORMAL|GDEXTENSION_METHOD_FLAG_STATIC,
        .has_return_value=1,.return_value_info=&ret,.argument_count=5,.arguments_info=args,.arguments_metadata=meta
    };
    register_method(library,&class_name,&api);
    for (int i=0;i<5;i++) drop_name(arg_names+i);
    drop_name(&method);
    drop_name(&parent);
    drop_string(&str);
    drop_name(&empty);
}
static void stop(void *ctx,GDExtensionInitializationLevel level) {
    if (level!=GDEXTENSION_INITIALIZATION_SCENE) return;
    bw_shutdown();
    unregister_class(library,&class_name);
    drop_name(&class_name);
}

#ifdef _WIN32
__declspec(dllexport)
#else
__attribute__((visibility("default")))
#endif
GDExtensionBool breakwater_init(GDExtensionInterfaceGetProcAddress get,
                                GDExtensionClassLibraryPtr lib,GDExtensionInitialization *init) {
    library=lib;
    register_class=(GDExtensionInterfaceClassdbRegisterExtensionClass6)get("classdb_register_extension_class6");
    if (!register_class) return 0;
    register_method=(GDExtensionInterfaceClassdbRegisterExtensionClassMethod)get("classdb_register_extension_class_method");
    unregister_class=(GDExtensionInterfaceClassdbUnregisterExtensionClass)get("classdb_unregister_extension_class");
    new_name=(GDExtensionInterfaceStringNameNewWithLatin1Chars)get("string_name_new_with_latin1_chars");
    new_string=(GDExtensionInterfaceStringNewWithUtf8Chars)get("string_new_with_utf8_chars");
    type_of=(GDExtensionInterfaceVariantGetType)get("variant_get_type");
    GDExtensionInterfaceGetVariantFromTypeConstructor from;
    GDExtensionInterfaceGetVariantToTypeConstructor to;
    GDExtensionInterfaceVariantGetPtrDestructor drop;
    from=(GDExtensionInterfaceGetVariantFromTypeConstructor)get("get_variant_from_type_constructor");
    to=(GDExtensionInterfaceGetVariantToTypeConstructor)get("get_variant_to_type_constructor");
    drop=(GDExtensionInterfaceVariantGetPtrDestructor)get("variant_get_ptr_destructor");
    to_int=to(GDEXTENSION_VARIANT_TYPE_INT);
    from_string=from(GDEXTENSION_VARIANT_TYPE_STRING);
    drop_name=drop(GDEXTENSION_VARIANT_TYPE_STRING_NAME);
    drop_string=drop(GDEXTENSION_VARIANT_TYPE_STRING);
    init->minimum_initialization_level=GDEXTENSION_INITIALIZATION_SCENE;
    init->initialize=start;
    init->deinitialize=stop;
    init->userdata=NULL;
    return 1;
}
