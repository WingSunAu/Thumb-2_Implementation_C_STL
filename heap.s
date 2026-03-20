		AREA	|.text|, CODE, READONLY, ALIGN=2
		THUMB

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
; System Call Table
HEAP_TOP	EQU		0x20001000
HEAP_BOT	EQU		0x20004FE0
MAX_SIZE	EQU		0x00004000		; 16KB = 2^14
MIN_SIZE	EQU		0x00000020		; 32B  = 2^5
	
MCB_TOP		EQU		0x20006800      ; 2^10B = 1K Space
MCB_BOT		EQU		0x20006BFE
MCB_ENT_SZ	EQU		0x00000002		; 2B per entry
MCB_TOTAL	EQU		512				; 2^9 = 512 entries
	
INVALID		EQU		-1				; an invalid id
	
;
; Each MCB Entry
; FEDCBA9876543210
; 00SSSSSSSSS0000U					S bits are used for Heap size, U=1 Used U=0 Not Used

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
; Memory Control Block Initialization
; void _kinit( )
; this routine must be called from Reset_Handler in startup_TM4C129.s
; before you invoke main( ) in driver_keil
		EXPORT	_kinit
_kinit
		; you must correctly set the value of each MCB block
		; complete your code
		LDR 	r0, =HEAP_TOP
		LDR		r1, =HEAP_BOT
		MOVS	r2, #0
heaplp	STR		r2, [r0], #4 	;For each space in heap memory region
		CMP		r0, r1
		BLS		heaplp
		LDR		r0, =MCB_TOP 	;initialize first mcb_addr to represent entire heap block by setting it to max_size/ 0x4000
		LDR		r1, =MAX_SIZE
		STRH	r1, [r0]
		ADD		r0, #2
		LDR		r1, =MCB_BOT
MCBlp	STRH	r2, [r0], #2 	;for each remaining mcb_addresses
		CMP		r0, r1
		BLS		MCBlp
		BX		lr

;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
; Kernel Memory Allocation
; void* _k_alloc( int size )
		EXPORT	_kalloc
_kalloc
		; complete your code
		; return value should be saved into r0
        MOV     r4, r0             
        LDR     r1, =MCB_TOP       

kalloc_search
        LDRH    r2, [r1]           
        CMP     r2, #0
        BEQ     next_block        
        TST     r2, #1            
        BNE     next_block         
        BIC     r3, r2, #1         
        CMP     r3, r4
        BLT     next_block        

split_check
        LSRS    r5, r3, #1          
        CMP     r5, r4
        BLT     allocate_block     
        LSRS    r6, r5, #4         
        STRH    r5, [r1]
		LDRH	r2, [r1]
        ADD     r7, r1, r6
        STRH    r5, [r7]            
        MOV     r3, r5            
		CMP     r5, r4
        BEQ     allocate_block     
        B       split_check         

allocate_block
        ORR     r2, r2, #1         
        STRH    r2, [r1]			
        LDR     r7, =MCB_TOP
        SUB     r3, r1, r7         
;        LSRS    r3, r3, #2         
        LSL     r3, r3, #4          
        LDR     r7, =HEAP_TOP
        ADD     r0, r7, r3         
        BX      lr

next_block
        ADD     r1, r1, #2          
        LDR     r7, =MCB_BOT
        CMP     r1, r7
        BLS     kalloc_search

        MOVS    r0, #0              
        BX      lr
		
;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;;
; Kernel Memory De-allocation
; void *_kfree( void *ptr )
		EXPORT	_kfree
_kfree
		; complete your code
		; return value should be saved into r0
		PUSH	{r4-r7, lr}
		MOV		r4, r0				
		LDR		r1, =HEAP_TOP
		CMP		r0, r1
		BLO		kfree_fail
		LDR		r2, =HEAP_BOT
		CMP		r0, r2
		BHI		kfree_fail
		SUB		r0, r0, r1				
		LSRS	r0, r0, #4				
		LDR		r1, =MCB_TOP
		ADD		r0, r1, r0				
		LDRH	r2, [r0]				
		TST		r2, #1					
		BEQ		kfree_fail				
		LSRS	r3, r2, #4				
		LSL		r2, r3, #4				
		STRH	r2, [r0]	
		
rfreelp
		LDR		r1, =MCB_TOP
		SUB		r5, r0, r1				
		TST		r5, r3					
		BNE		rfree_right

rfree_left
		ADD		r6, r0, r3				
		LDR		r7, =MCB_BOT
		CMP		r6, r7
		BHS		rfree_done				
		LDRH	r7, [r6]				
		TST		r7, #1
		BNE		rfree_done				
		BIC		r7, r7, #1				
		CMP		r7, r2
		BNE		rfree_done				
		MOVS	r5, #0
		STRH	r5, [r6]				
		LSL		r2, r2, #1				
		STRH	r2, [r0]				
		LSRS	r3, r2, #4				
		B		rfreelp
		
rfree_right
		SUB		r6, r0, r3				
		CMP		r6, r1					
		BLO		rfree_done				
		LDRH	r7, [r6]				
		TST		r7, #1
		BNE		rfree_done				
		BIC		r7, r7, #1				
		CMP		r7, r2
		BNE		rfree_done				
		MOVS	r5, #0
		STRH	r5, [r0]				
		LSL		r2, r7, #1				
		STRH	r2, [r6]				
		MOV		r0, r6					
		LSRS	r3, r2, #4			
		B		rfreelp

rfree_done
		MOV		r0, r4					
		POP		{r4-r7, lr}
		BX		lr

kfree_fail
		MOVS	r0, #0					
		POP		{r4-r7, lr}
		BX		lr
		
		END