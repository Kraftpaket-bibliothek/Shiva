//! Shiva 2.0 — FFI & C-ABI Layout Tests
//!
//! Verifies struct size, alignment, field offsets, null-pointer guards,
//! invalid-limit rejection, and unaligned pointer safety across `src/ffi.rs`.

use shiva::ffi::{shiva_create, shiva_default_input, shiva_destroy, shiva_step};
use shiva::protocol::shivaSide::ShivaOutputDTO;
use shiva::protocol::systemSide::SystemInputDTO;
use std::mem::{align_of, offset_of, size_of};
use std::ptr;

#[test]
fn test_dto_c_abi_layout() {
    assert_eq!(size_of::<SystemInputDTO>(), 832);
    assert_eq!(align_of::<SystemInputDTO>(), 64);
    assert_eq!(offset_of!(SystemInputDTO, state), 0);
    assert_eq!(offset_of!(SystemInputDTO, setpoint), 256);
    assert_eq!(offset_of!(SystemInputDTO, state_stack), 384);
    assert_eq!(offset_of!(SystemInputDTO, action_stack), 640);
    assert_eq!(offset_of!(SystemInputDTO, hard_boundaries), 768);
    assert_eq!(offset_of!(SystemInputDTO, previous_rewards), 800);
    assert_eq!(offset_of!(SystemInputDTO, timestep), 808);

    assert_eq!(size_of::<ShivaOutputDTO>(), 448);
    assert_eq!(align_of::<ShivaOutputDTO>(), 64);
    assert_eq!(offset_of!(ShivaOutputDTO, state), 0);
    assert_eq!(offset_of!(ShivaOutputDTO, reward), 256);
    assert_eq!(offset_of!(ShivaOutputDTO, mask), 260);
    assert_eq!(offset_of!(ShivaOutputDTO, final_action), 292);
}

#[test]
fn test_ffi_create_validation() {
    unsafe {
        // Default args (0 rows, equal limits) succeed
        let h_default = shiva_create(0, 0.0, 0.0);
        assert!(!h_default.is_null());
        shiva_destroy(h_default);

        // Explicit valid args succeed
        let h_valid = shiva_create(16, -2.0, 2.0);
        assert!(!h_valid.is_null());
        shiva_destroy(h_valid);

        // Invalid limits return NULL
        assert!(shiva_create(16, f32::NAN, 1.0).is_null());
        assert!(shiva_create(16, -1.0, f32::NAN).is_null());
        assert!(shiva_create(16, f32::NEG_INFINITY, 1.0).is_null());
        assert!(shiva_create(16, -1.0, f32::INFINITY).is_null());
        assert!(shiva_create(16, 1.0, -1.0).is_null());
    }
}

#[test]
fn test_ffi_null_pointer_guards() {
    unsafe {
        shiva_destroy(ptr::null_mut());
        shiva_default_input(ptr::null_mut());

        let mut input = SystemInputDTO::default();
        let mut output = ShivaOutputDTO::default();

        assert_eq!(shiva_step(ptr::null_mut(), &input, &mut output), -1);

        let handle = shiva_create(20, -1.0, 1.0);
        assert!(!handle.is_null());
        assert_eq!(shiva_step(handle, ptr::null(), &mut output), -2);
        assert_eq!(shiva_step(handle, &input, ptr::null_mut()), -2);
        assert_eq!(shiva_step(handle, &input, &mut output), 0);

        shiva_default_input(&mut input);
        assert_eq!(input.timestep, 0);
        assert_eq!(input.previous_rewards, 0.0);

        shiva_destroy(handle);
    }
}

#[test]
fn test_ffi_unaligned_buffers() {
    unsafe {
        let handle = shiva_create(20, -1.0, 1.0);
        assert!(!handle.is_null());

        // Allocate oversized byte buffers and shift by +1 byte so pointers are unaligned
        let mut in_buf = vec![0xAAu8; size_of::<SystemInputDTO>() + 1];
        let mut out_buf = vec![0xBBu8; size_of::<ShivaOutputDTO>() + 1];

        let unaligned_in = in_buf.as_mut_ptr().add(1) as *mut SystemInputDTO;
        let unaligned_out = out_buf.as_mut_ptr().add(1) as *mut ShivaOutputDTO;

        shiva_default_input(unaligned_in);
        let rc = shiva_step(handle, unaligned_in, unaligned_out);
        assert_eq!(rc, 0);

        let out = ptr::read_unaligned(unaligned_out);
        for &a in out.final_action.iter() {
            assert!(a.is_finite());
        }

        shiva_destroy(handle);
    }
}
