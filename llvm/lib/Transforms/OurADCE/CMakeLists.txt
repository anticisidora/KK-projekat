add_llvm_library( LLVMOurADCE MODULE BUILDTREE_ONLY
        ADCE.cpp

        DEPENDS
        intrinsics_gen
        PLUGIN_TOOL
        opt
)