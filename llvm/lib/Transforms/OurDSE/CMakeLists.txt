add_llvm_library( LLVMOurDeadStoreEliminationPass MODULE BUILDTREE_ONLY
        DSE.cpp


        DEPENDS
        intrinsics_gen
        PLUGIN_TOOL
        opt
)