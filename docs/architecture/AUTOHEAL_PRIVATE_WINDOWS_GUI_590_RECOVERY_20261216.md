# AutoHeal private Qt GUI — CI590 build recovery
Single-Writer Epoch · O2-P1 frozen · production HOLD · no physical activation.

CI589 run 49733044868, HEAD fe7c859587d590bc6bfaac8881c609bf99e0caae, verified FAILURE, 3m44s. Product job 153203626142, step 16 (Build actual Product Release with exact CI provenance) failed; scope selection and RP private math strict FP Linux succeeded, five jobs skipped. Diagnostics artifact 16969331481 retained. Earlier paired worker, RAW owner and MBEQ kernel checks passed.

Exact job-log diagnostic: MSVC C1083 in app/src/internal/m18_product_controller_binding.hpp:7, cannot open audition_region_view_model.hpp, while compiling app/src/internal/rp_private_review_gui_binding.cpp. Product compile command lacks app/src in its private include paths; the existing ProjectSession target already provides it. Recovery adds that target-private path only. No global include change, no controller registration, no DSP, policy, test-gate, or consent change.

Re-run the same focused Product and Linux gates. The complete GUI tests were not reached in CI589 and are not yet qualified. No local Windows compilation claimed. No physical listening, productive activation, FQ, O2-P1 or SR change.
